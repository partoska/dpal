/*
 * Daemon Pal - Compact user-space tool/library for process management.
 * Copyright (C) 2024 Fabrika Charvat s.r.o. All rights reserved.
 * Developed by Partoska Laboratory team, <https://lab.partoska.com>
 *
 * MIT License
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to
 * deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or
 * sell copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
 * FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS
 * IN THE SOFTWARE.
 *
 * You can contact the author(s) via email at ask <at> partoska.com.
 */

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "bus/job.h"
#include "core/logfile.h"
#include "plat/child.h"
#include "plat/common.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* A process that keeps exiting is started once per this time in
 * milliseconds, even without RestartSec. */
#define DP_START_PERIOD (1000)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* One output of a job on its way to the log. */
typedef struct DPJobOutput
{
  DPJob *job;
  DPLogFile log;
  DPBool failing; /* Reported already. */
} DPJobOutput;

struct DPJob
{
  const DPHost *host;
  DPSpec *spec;
  DPChild *child; /* While running or stopping. */
  DPJobOutput outputs[2];
  DPState state;
  DPBool again;      /* Start once stopped, unless leaving. */
  DPBool leaving;    /* To be destroyed once stopped. */
  DPQword startedAt; /* Last start, or attempt of one. */
  DPQword due;       /* Time to start when waiting, to kill when stopping. */
  DPDword restarts;
  DPExit exit;
  DPInt code;
  DPChar reason[DP_REASON_MAX];
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Logs
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Reports a problem with a log once, until it is over. The process goes on
 * without it. */
static DPVoid
dpJobCheckLog (DPJobOutput *output, DPInt code)
{
  if (code != 0 && !output->failing)
    {
      DPChar reason[DP_REASON_MAX];
      dpSysErrorText (code, reason, sizeof (reason));
      dpLog (&output->job->host->logger, DP_LOG_WARNING,
             "%s: Cannot write the log: %s", output->job->spec->name, reason);
    }

  output->failing = code != 0;
}

static DPVoid
dpJobReceive (DPVoid *user, const DPChar *data, DPSize size)
{
  DPJobOutput *output = user;
  if (size > 0)
    {
      dpJobCheckLog (output, dpLogFileWrite (&output->log, data, size));
    }
}

static DPVoid
dpJobOpenLogs (DPJob *job)
{
  const DPSpec *spec = job->spec;
  for (DPInt i = DP_STDOUT; i <= DP_STDERR; ++i)
    {
      DPJobOutput *output = &job->outputs[i];
      dpJobCheckLog (output,
                     dpLogFileOpen (&output->log, job->host->workdir,
                                    spec->name, (DPOutput)i, spec->logMaxSize,
                                    spec->logRotation));
      dpStreamWatch (dpChildOutput (job->child, (DPOutput)i), dpJobReceive,
                     output);
    }
}

/* Stores what the process has left in its pipes. */
static DPVoid
dpJobCloseLogs (DPJob *job)
{
  for (DPInt i = DP_STDOUT; i <= DP_STDERR; ++i)
    {
      dpStreamDrain (dpChildOutput (job->child, (DPOutput)i));
      dpLogFileClose (&job->outputs[i].log);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Transitions
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpJobSetStopped (DPJob *job)
{
  job->state = DP_STOPPED;
  job->again = DP_FALSE;
  job->due = DP_NEVER;
}

/* Schedules the next start of a process that has ended or did not start. */
static DPVoid
dpJobSetWaiting (DPJob *job)
{
  DPQword wanted = dpTimeNow () + (DPQword)job->spec->restartSec * 1000;
  DPQword allowed = job->startedAt + DP_START_PERIOD;
  job->state = DP_WAITING;
  job->due = wanted > allowed ? wanted : allowed;
}

/* Schedules the end of a process that does not stop, if there is to be one. */
static DPVoid
dpJobSetPatience (DPJob *job)
{
  DPQword limit
      = job->spec->stopSec > 0 ? job->spec->stopSec : DP_CHILD_STOP_SEC;
  job->due = limit > 0 ? dpTimeNow () + limit * 1000 : DP_NEVER;
}

/* Runs the process now. */
static DPStatus
dpJobLaunch (DPJob *job, DPError *error)
{
  const DPSpec *spec = job->spec;
  job->again = DP_FALSE;
  job->startedAt = dpTimeNow ();

  DPChar dir[DP_PATH_MAX];
  DPBool inDir = DP_TRUE;
  DPInt code
      = dpPathJoin (job->host->workdir, spec->dir, dir, sizeof (dir))
            ? dpChildStart (&job->child, job->host->loop, spec, dir, &inDir)
            : dpSysPathTooLong ();
  if (code != 0)
    {
      DPStatus status
          = dpFailSys (error, DP_ESTART, code, "%s: Cannot %s %s", spec->name,
                       inDir ? "enter" : "run", inDir ? spec->dir : spec->app);
      job->exit = DP_EXIT_START;
      job->code = code;
      dpStrFmt (job->reason, sizeof (job->reason), "%s",
                error->message + dpStrLen (spec->name) + 2);
      dpJobSetWaiting (job);
      dpLog (&job->host->logger, DP_LOG_WARNING, "%s", error->message);

      return status;
    }

  job->state = DP_RUNNING;
  job->due = DP_NEVER;
  dpJobOpenLogs (job);
  dpLog (&job->host->logger, DP_LOG_INFO, "%s: Started as %d", spec->name,
         dpChildPid (job->child));

  return DP_OK;
}

static DPStatus
dpJobRelaunch (DPJob *job, DPError *error)
{
  ++job->restarts;

  return dpJobLaunch (job, error);
}

/* Cleans up after the process that has ended and decides what is next. */
static DPVoid
dpJobEnd (DPJob *job, DPExit exit, DPInt code)
{
  const DPLogger *logger = &job->host->logger;
  if (job->state == DP_STOPPING && job->spec->stopSec > 0)
    {
      // What it has left running had its chance as well.
      dpChildKill (job->child);
    }

  dpJobCloseLogs (job);
  dpChildRelease (job->child);
  job->child = NULL;
  job->exit = exit;
  job->code = code;
  job->reason[0] = '\0';
  dpLog (logger, DP_LOG_INFO,
         exit == DP_EXIT_CODE ? "%s: Exited with code %d"
                              : "%s: Ended by signal %d",
         job->spec->name, code);

  if (job->state != DP_STOPPING)
    {
      dpJobSetWaiting (job);
    }
  else if (job->again && !job->leaving)
    {
      DPError error;
      dpJobRelaunch (job, &error);
    }
  else
    {
      dpJobSetStopped (job);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPJob *
dpJobInit (const DPHost *host, DPSpec *spec)
{
  DPJob *job = dpMemZalloc (sizeof (*job));
  if (!job)
    {
      dpMemFree (spec);

      return NULL;
    }

  job->host = host;
  job->spec = spec;
  job->outputs[DP_STDOUT].job = job;
  job->outputs[DP_STDERR].job = job;
  dpJobSetStopped (job);

  return job;
}

DPVoid
dpJobDestroy (DPJob *job)
{
  dpChildRelease (job->child);
  dpLogFileClose (&job->outputs[DP_STDOUT].log);
  dpLogFileClose (&job->outputs[DP_STDERR].log);
  dpMemFree (job->spec);
  dpMemFree (job);
}

const DPSpec *
dpJobSpec (const DPJob *job)
{
  return job->spec;
}

DPState
dpJobState (const DPJob *job)
{
  return job->state;
}

DPVoid
dpJobInfo (const DPJob *job, DPInfo *info)
{
  info->id = job->spec->id;
  info->state
      = job->leaving && job->state == DP_STOPPING ? DP_REMOVING : job->state;
  info->pid = job->child ? dpChildPid (job->child) : DP_PID_NONE;
  info->restarts = job->restarts;
  info->uptime = job->child ? (dpTimeNow () - job->startedAt) / 1000 : 0;
  info->exit = job->exit;
  info->code = job->code;
  dpStrFmt (info->name, sizeof (info->name), "%s", job->spec->name);
  dpStrFmt (info->reason, sizeof (info->reason), "%s", job->reason);
}

DPStatus
dpJobStart (DPJob *job, DPError *error)
{
  switch (job->state)
    {
    case DP_STOPPED:
      return dpJobLaunch (job, error);
    case DP_STOPPING:
      job->again = DP_TRUE;
      return DP_OK;
    default:
      return DP_OK;
    }
}

DPVoid
dpJobStop (DPJob *job)
{
  if (!job->child)
    {
      dpJobSetStopped (job);

      return;
    }

  job->again = DP_FALSE;
  if (job->state != DP_STOPPING)
    {
      job->state = DP_STOPPING;
      dpJobSetPatience (job);
      dpLog (&job->host->logger, DP_LOG_INFO, "%s: Stopping", job->spec->name);
    }

  dpChildStop (job->child);
}

DPStatus
dpJobRestart (DPJob *job, DPError *error)
{
  if (job->state == DP_STOPPED)
    {
      return dpJobLaunch (job, error);
    }

  if (job->state == DP_WAITING)
    {
      return dpJobRelaunch (job, error);
    }

  dpJobStop (job);
  job->again = DP_TRUE;

  return DP_OK;
}

DPVoid
dpJobUpdate (DPJob *job, DPSpec *spec)
{
  DPBool newDelay = spec->restartSec != job->spec->restartSec;
  DPBool newPatience = spec->stopSec != job->spec->stopSec;
  spec->id = job->spec->id;
  dpMemFree (job->spec);
  job->spec = spec;

  for (DPInt i = DP_STDOUT; i <= DP_STDERR; ++i)
    {
      dpLogFileSetLimit (&job->outputs[i].log, spec->logMaxSize,
                         spec->logRotation);
    }

  if (job->state == DP_WAITING && newDelay)
    {
      dpJobSetWaiting (job);
    }
  else if (job->state == DP_STOPPING && newPatience)
    {
      dpJobSetPatience (job);
    }
}

DPVoid
dpJobLeave (DPJob *job)
{
  if (job->state != DP_STOPPING)
    {
      DPBool active = dpJobActive (job);
      dpJobStop (job);
      job->again = active;
    }

  job->leaving = DP_TRUE;
}

DPVoid
dpJobStay (DPJob *job)
{
  job->leaving = DP_FALSE;
}

DPBool
dpJobLeaving (const DPJob *job)
{
  return job->leaving;
}

DPBool
dpJobActive (const DPJob *job)
{
  return job->state == DP_STOPPING ? job->again : job->state != DP_STOPPED;
}

DPVoid
dpJobTick (DPJob *job)
{
  DPExit exit;
  DPInt code;
  if (job->child && dpChildEnded (job->child, &exit, &code))
    {
      dpJobEnd (job, exit, code);
    }

  if (dpTimeNow () < job->due)
    {
      return;
    }

  if (job->state == DP_WAITING)
    {
      DPError error;
      dpJobRelaunch (job, &error);
    }
  else if (job->state == DP_STOPPING)
    {
      job->due = DP_NEVER;
      dpLog (&job->host->logger, DP_LOG_WARNING,
             "%s: Did not stop in time, killing it", job->spec->name);
      dpChildKill (job->child);
    }
}

DPQword
dpJobDue (const DPJob *job)
{
  return job->due;
}
