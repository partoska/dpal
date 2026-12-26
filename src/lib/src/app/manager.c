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

#include "app/manager.h"
#include "core/workdir.h"
#include "plat/common.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Seconds the processes have to end when shutting down. */
#define DP_SHUTDOWN_SEC (16)

/* Longest wait in milliseconds, so that it fits an int. */
#define DP_WAIT_MAX (3600000)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Finds a job for a public function, which fails when there is none. */
static DPJob *
dpJobById (DPManager *manager, DPId id)
{
  DPJob *job = dpRegistryFindId (&manager->registry, id);
  if (!job)
    {
      dpFail (&manager->error, DP_EMISSING, "Process not found: %d", id);
    }

  return job;
}

/* Finds a job that can be started, or records why there is none. */
static DPStatus
dpJobToStart (DPManager *manager, DPId id, DPJob **job)
{
  *job = dpJobById (manager, id);
  if (!*job)
    {
      return DP_EMISSING;
    }

  if (dpJobLeaving (*job))
    {
      return dpFail (&manager->error, DP_EACTIVE,
                     "%s: It is being removed, but has not ended yet",
                     dpJobSpec (*job)->name);
    }

  return dpManagerCanStart (manager) ? DP_OK : DP_ESTART;
}

/* Does the work of each job and removes those that have left. */
static DPVoid
dpTickAll (DPManager *manager)
{
  DPRegistry *registry = &manager->registry;
  DPSize i = 0;
  while (i < registry->count)
    {
      DPJob *job = registry->jobs[i];
      dpJobTick (job);
      if (dpJobLeaving (job) && dpJobState (job) == DP_STOPPED)
        {
          dpRegistryRemove (registry, job);
        }
      else
        {
          ++i;
        }
    }
}

static DPVoid
dpBeginShutdown (DPManager *manager)
{
  DPQword limit = DP_SHUTDOWN_SEC;
  for (DPSize i = 0; i < manager->registry.count; ++i)
    {
      DPJob *job = manager->registry.jobs[i];
      if (dpJobSpec (job)->stopSec >= limit)
        {
          limit = (DPQword)dpJobSpec (job)->stopSec + 1;
        }

      dpJobStop (job);
    }

  manager->closing = DP_TRUE;
  manager->deadline = dpTimeNow () + limit * 1000;
  dpLog (&manager->host.logger, DP_LOG_INFO, "Shutting down");
}

/* Tells whether a shutdown has nothing to wait for anymore. */
static DPBool
dpEndShutdown (DPManager *manager)
{
  DPBool late = dpTimeNow () >= manager->deadline;
  DPBool ended = DP_TRUE;
  for (DPSize i = 0; i < manager->registry.count; ++i)
    {
      const DPJob *job = manager->registry.jobs[i];
      if (dpJobState (job) == DP_STOPPED)
        {
          continue;
        }

      ended = DP_FALSE;
      if (late)
        {
          dpLog (&manager->host.logger, DP_LOG_WARNING,
                 "%s: Still running, left behind", dpJobSpec (job)->name);
        }
    }

  return ended || late;
}

/* Shortens a wait to the time when a job or the shutdown needs attention. */
static DPInt
dpWaitTime (const DPManager *manager, DPInt timeout)
{
  DPQword due = manager->closing ? manager->deadline : DP_NEVER;
  for (DPSize i = 0; i < manager->registry.count; ++i)
    {
      DPQword time = dpJobDue (manager->registry.jobs[i]);
      due = time < due ? time : due;
    }

  if (due == DP_NEVER)
    {
      return timeout;
    }

  DPQword now = dpTimeNow ();
  DPQword wait = due > now ? due - now : 0;
  wait = wait < DP_WAIT_MAX ? wait : DP_WAIT_MAX;

  return timeout >= 0 && (DPQword)timeout < wait ? timeout : (DPInt)wait;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public - Manager
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPManager *
dpInit (const DPChar *workdir)
{
  DPManager *manager = dpMemZalloc (sizeof (*manager));
  if (!manager)
    {
      return NULL;
    }

  manager->host.loop = dpLoopInit ();
  if (!manager->host.loop
      || dpWorkdirFind (workdir, manager->host.workdir, &manager->error)
             != DP_OK)
    {
      dpDestroy (manager);

      return NULL;
    }

  return manager;
}

DPVoid
dpDestroy (DPManager *manager)
{
  if (!manager)
    {
      return;
    }

  dpServerDestroy (manager->server);
  dpRegistryClear (&manager->registry);
  dpLoopDestroy (manager->host.loop);
  dpMemFree (manager);
}

const DPError *
dpError (const DPManager *manager)
{
  return &manager->error;
}

DPVoid
dpLogSetHandler (DPManager *manager, DPLogFn handler, DPVoid *user)
{
  manager->host.logger.handler = handler;
  manager->host.logger.user = user;
}

DPBool
dpRun (DPManager *manager, DPInt timeout)
{
  if (manager->shutdown && !manager->closing)
    {
      dpBeginShutdown (manager);
    }

  if (manager->closing && dpEndShutdown (manager))
    {
      manager->error.status = DP_OK;
      manager->error.message[0] = '\0';

      return DP_FALSE;
    }

  DPInt code = dpLoopWait (manager->host.loop, dpWaitTime (manager, timeout));
  if (code != 0)
    {
      dpFailSys (&manager->error, DP_ESYS, code, "Cannot wait for events");

      return DP_FALSE;
    }

  dpTickAll (manager);

  return DP_TRUE;
}

DPVoid
dpShutdown (DPManager *manager)
{
  manager->shutdown = 1;
  dpLoopWake (manager->host.loop);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public - Processes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPStatus
dpAdd (DPManager *manager, const DPSpec *spec, DPId *id)
{
  DPJob *job;
  DPStatus status = dpRegistryAdd (&manager->registry, &manager->host, spec,
                                   &job, &manager->error);
  if (status != DP_OK)
    {
      return status;
    }

  if (spec->maxMemory > 0)
    {
      dpLog (&manager->host.logger, DP_LOG_WARNING,
             "%s: MaxMemory has no effect yet", dpJobSpec (job)->name);
    }

  if (id)
    {
      *id = dpJobSpec (job)->id;
    }

  return DP_OK;
}

DPStatus
dpRemove (DPManager *manager, DPId id)
{
  DPJob *job = dpJobById (manager, id);
  if (!job)
    {
      return DP_EMISSING;
    }

  if (dpJobState (job) != DP_STOPPED)
    {
      return dpFail (&manager->error, DP_EACTIVE,
                     "%s: The process has to be stopped first",
                     dpJobSpec (job)->name);
    }

  dpRegistryRemove (&manager->registry, job);

  return DP_OK;
}

DPStatus
dpStart (DPManager *manager, DPId id)
{
  DPJob *job;
  DPStatus status = dpJobToStart (manager, id, &job);

  return status == DP_OK ? dpJobStart (job, &manager->error) : status;
}

DPStatus
dpStop (DPManager *manager, DPId id)
{
  DPJob *job = dpJobById (manager, id);
  if (!job)
    {
      return DP_EMISSING;
    }

  dpJobStop (job);

  return DP_OK;
}

DPStatus
dpRestart (DPManager *manager, DPId id)
{
  DPJob *job;
  DPStatus status = dpJobToStart (manager, id, &job);

  return status == DP_OK ? dpJobRestart (job, &manager->error) : status;
}

DPSize
dpCount (const DPManager *manager)
{
  return manager->registry.count;
}

DPBool
dpAt (const DPManager *manager, DPSize index, DPInfo *info)
{
  if (index >= manager->registry.count)
    {
      return DP_FALSE;
    }

  dpJobInfo (manager->registry.jobs[index], info);

  return DP_TRUE;
}

DPStatus
dpFind (DPManager *manager, const DPChar *target, DPInfo *info)
{
  const DPJob *job = dpRegistryFind (&manager->registry, target);
  if (!job)
    {
      return dpFail (&manager->error, DP_EMISSING, "Process not found: %s",
                     target);
    }

  dpJobInfo (job, info);

  return DP_OK;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Process list
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPStatus
dpLoadSpec (DPVoid *user, const DPSpec *spec)
{
  return dpAdd (user, spec, NULL);
}

/* Appends the contents of a file to a buffer. */
static DPInt
dpReadAll (const DPChar *path, DPBuffer *text)
{
  DPFile *file;
  DPInt code = dpFileOpen (&file, path, DP_FILE_READ);
  if (code != 0)
    {
      return code;
    }

  DPChar data[4096];
  DPSize got;
  do
    {
      code = dpFileRead (file, data, sizeof (data), &got);
      dpBufferAdd (text, data, got);
    }
  while (code == 0 && got > 0);

  dpFileClose (file);

  return code == 0 && text->failed ? dpSysOutOfMemory () : code;
}

static DPInt
dpWriteAll (const DPChar *path, const DPBuffer *text)
{
  DPFile *file;
  DPInt code = dpFileOpen (&file, path, DP_FILE_WRITE);
  if (code != 0)
    {
      return code;
    }

  code = dpFileWrite (file, text->data, text->size);
  DPInt closed = dpFileClose (file);

  return code != 0 ? code : closed;
}

/* Replaces a file in one step: it has either the old or the new contents,
 * whatever happens meanwhile. */
static DPInt
dpReplaceAll (const DPChar *path, const DPBuffer *text)
{
  DPChar target[DP_PATH_MAX];
  DPChar temp[DP_PATH_MAX];
  dpPathResolve (path, target);
  if (!dpStrFmt (temp, sizeof (temp), "%s.tmp", target))
    {
      return dpSysPathTooLong ();
    }

  DPInt code = dpWriteAll (temp, text);
  if (code == 0)
    {
      code = dpPathRename (temp, target);
    }

  if (code != 0)
    {
      dpPathRemove (temp);
    }

  return code;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPBool
dpManagerCanStart (DPManager *manager)
{
  if (manager->closing)
    {
      dpFail (&manager->error, DP_ESTART,
              "Nothing can be started during a shutdown");
    }

  return !manager->closing;
}

DPStatus
dpManagerRead (DPManager *manager, const DPChar *path, DPBool create,
               DPIniFn fn, DPVoid *user)
{
  DPChar list[DP_PATH_MAX];
  dpPathJoin (manager->host.workdir, DP_LIST_NAME, list, sizeof (list));
  path = path ? path : list;

  DPBuffer text = { 0 };
  DPInt code = dpReadAll (path, &text);
  if (create && dpPathMissing (code))
    {
      code = dpWriteAll (path, &text);
    }

  DPStatus status = code == 0
                        ? dpIniParse (&text, fn, user, &manager->host.logger,
                                      &manager->error)
                        : dpFailSys (&manager->error, DP_ESYS, code,
                                     "Cannot read %s", path);
  dpBufferFree (&text);

  return status;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public - Process list
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPStatus
dpLoad (DPManager *manager, const DPChar *path)
{
  return dpManagerRead (manager, path, !path, dpLoadSpec, manager);
}

DPStatus
dpSave (DPManager *manager, const DPChar *path)
{
  DPBuffer text = { 0 };
  dpIniBegin (&text);

  DPStatus status = DP_OK;
  for (DPSize i = 0; i < manager->registry.count && status == DP_OK; ++i)
    {
      const DPJob *job = manager->registry.jobs[i];
      if (!dpJobLeaving (job))
        {
          status = dpIniAdd (&text, dpJobSpec (job), &manager->error);
        }
    }

  if (status == DP_OK && text.failed)
    {
      status = dpFailMem (&manager->error);
    }

  if (status == DP_OK)
    {
      DPChar list[DP_PATH_MAX];
      dpPathJoin (manager->host.workdir, DP_LIST_NAME, list, sizeof (list));

      DPInt code
          = path ? dpWriteAll (path, &text) : dpReplaceAll (list, &text);
      if (code != 0)
        {
          status = dpFailSys (&manager->error, DP_ESYS, code,
                              "Cannot write %s", path ? path : list);
        }
    }

  dpBufferFree (&text);

  return status;
}
