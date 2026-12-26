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

#include "cmd.h"
#include "log.h"
#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* A command being executed. */
typedef struct DPCCall
{
  const DPCArgs *args;
  const DPChar *workdir;
  DPClient *client;
  DPCList list;
  DPCExit result; /* First failure, if any. */
} DPCCall;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Output
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpcFailCall (DPCCall *call)
{
  DPCExit code = dpcReport (call->args->format, dpClientError (call->client));
  call->result = call->result == DPC_EXIT_OK ? code : call->result;
}

/* Tells people what is going on. Other formats are read by programs. */
static DPVoid
dpcAnnounce (const DPCCall *call, const DPChar *verb, const DPChar *object,
             const DPChar *detail)
{
  if (call->args->format == DPC_FORMAT_PLAIN)
    {
      dpcPrint ("%s %s%s%s\n", verb, object, detail ? ": " : "",
                detail ? detail : "");
      dpcFlush ();
    }
}

static const DPChar *
dpcVerb (DPCCommand command)
{
  switch (command)
    {
    case DPC_START:
      return "Start";
    case DPC_STOP:
      return "Stop";
    case DPC_RESTART:
      return "Restart";
    case DPC_DELETE:
      return "Delete";
    default:
      return "List";
    }
}

/* Prints the process a command has changed. People have been told before. */
static DPVoid
dpcShow (DPCCall *call, const DPInfo *info)
{
  if (call->args->command == DPC_LIST
      || call->args->format != DPC_FORMAT_PLAIN)
    {
      dpcListAdd (&call->list, info);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Processes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Has the control process change a process, and waits for the result when
 * asked to. */
static DPStatus
dpcChange (DPCCall *call, const DPChar *target, DPInfo *info)
{
  DPClient *client = call->client;
  DPState goal = DP_RUNNING;
  DPStatus status = DP_OK;
  switch (call->args->command)
    {
    case DPC_DELETE:
      return dpClientRemove (client, target, info);
    case DPC_START:
      status = dpClientStart (client, target, info);
      break;
    case DPC_RESTART:
      status = dpClientRestart (client, target, info);
      break;
    default:
      status = dpClientStop (client, target, info);
      goal = DP_STOPPED;
      break;
    }

  if (status != DP_OK || !call->args->wait)
    {
      return status;
    }

  status
      = dpClientAwait (client, target, goal, call->args->timeout * 1000, info);
  if (status == DP_EMISSING && goal == DP_STOPPED
      && info->state == DP_REMOVING)
    {
      // It has ended, and a reload had it removed then.
      info->state = DP_STOPPED;
      info->pid = DP_PID_NONE;

      return DP_OK;
    }

  return status;
}

static DPVoid
dpcChangeOne (DPCCall *call, const DPChar *target)
{
  DPInfo info;
  if (dpcChange (call, target, &info) == DP_OK)
    {
      dpcShow (call, &info);
    }
  else
    {
      dpcFailCall (call);
    }
}

/* Lists a process, or all of them without a target. */
static DPVoid
dpcListSome (DPCCall *call, const DPChar *target)
{
  DPInfoList found;
  if (dpClientList (call->client, target, &found) != DP_OK)
    {
      dpcFailCall (call);

      return;
    }

  for (DPSize i = 0; i < found.count; ++i)
    {
      dpcShow (call, &found.items[i]);
    }

  dpInfoListFree (&found);
}

static DPVoid
dpcChangeAll (DPCCall *call)
{
  DPInfoList found;
  if (dpClientList (call->client, NULL, &found) != DP_OK)
    {
      dpcFailCall (call);

      return;
    }

  for (DPSize i = 0; i < found.count; ++i)
    {
      // One that is being removed can only be told to hurry up.
      if (found.items[i].state != DP_REMOVING
          || call->args->command == DPC_STOP)
        {
          dpcChangeOne (call, found.items[i].name);
        }
    }

  dpInfoListFree (&found);
}

static DPVoid
dpcApplyAll (DPCCall *call)
{
  dpcAnnounce (call, dpcVerb (call->args->command), "all processes", NULL);

  if (call->args->command == DPC_LIST)
    {
      dpcListSome (call, NULL);
    }
  else
    {
      dpcChangeAll (call);
    }
}

static DPVoid
dpcApplyEach (DPCCall *call)
{
  for (DPInt i = 0; i < call->args->operandCount; ++i)
    {
      const DPChar *target = call->args->operands[i];
      dpcAnnounce (call, dpcVerb (call->args->command), "process", target);
      if (call->args->command == DPC_LIST)
        {
          dpcListSome (call, target);
        }
      else
        {
          dpcChangeOne (call, target);
        }
    }
}

static DPVoid
dpcCreate (DPCCall *call)
{
  dpcAnnounce (call, "Create", "process", NULL);

  DPChar dir[DP_PATH_MAX];
  if (!dpcCurrentDir (dir, sizeof (dir)))
    {
      dpcPrintErr ("error: Cannot determine current directory\n");
      call->result = DPC_EXIT_FAILURE;

      return;
    }

  DPInt count = call->args->operandCount;
  const DPChar **args = dpcMemZalloc ((DPSize)count + 1, sizeof (*args));
  if (!args)
    {
      dpcPrintErr ("error: Out of memory\n");
      call->result = DPC_EXIT_FAILURE;

      return;
    }

  for (DPInt i = 0; i < count; ++i)
    {
      args[i] = call->args->operands[i];
    }

  DPSpec spec;
  dpSpecInit (&spec);
  spec.app = args[0];
  spec.dir = dir;
  spec.args = args;
  args[0] = dpcPathBase (args[0]);

  DPInfo info;
  if (dpClientAdd (call->client, &spec, &info) == DP_OK)
    {
      dpcShow (call, &info);
    }
  else
    {
      dpcFailCall (call);
    }

  dpcMemFree (args);
}

/* Reports a process that was to be started by a reload, but was not. */
static DPVoid
dpcCheckStart (DPCCall *call, const DPChange *change)
{
  DPBool starts
      = change->kind == DP_CHANGE_ADD || change->kind == DP_CHANGE_RESTART;
  if (starts && change->info.state == DP_WAITING
      && change->info.exit == DP_EXIT_START)
    {
      dpcReportStart (call->args->format, &change->info);
      call->result = DPC_EXIT_FAILURE;
    }
}

static DPVoid
dpcReload (DPCCall *call)
{
  const DPCArgs *args = call->args;
  DPDword flags = (args->dryRun ? DP_RELOAD_DRY_RUN : 0)
                  | (args->all ? DP_RELOAD_START : 0);
  dpcAnnounce (call, "Reloading", args->path ? "from file" : "process list",
               args->path);

  DPChangeList changes;
  if (dpClientReload (call->client, args->path, flags, &changes) != DP_OK)
    {
      dpcFailCall (call);

      return;
    }

  for (DPSize i = 0; i < changes.count; ++i)
    {
      dpcListAddChange (&call->list, &changes.items[i], args->dryRun);
      if (!args->dryRun)
        {
          dpcCheckStart (call, &changes.items[i]);
        }
    }

  if (changes.count == 0)
    {
      dpcAnnounce (call, "Nothing", "to change", NULL);
    }

  dpChangeListFree (&changes);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Logs
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpcFollow (DPCCall *call)
{
  const DPCArgs *args = call->args;
  DPInt count = args->all ? 1 : args->operandCount;
  DPCLog *log = dpcLogInit (call->workdir);
  if (!log)
    {
      dpcPrintErr ("error: Out of memory\n");
      call->result = DPC_EXIT_FAILURE;

      return;
    }

  for (DPInt i = 0; i < count; ++i)
    {
      DPInfoList found;
      if (dpClientList (call->client, args->all ? NULL : args->operands[i],
                        &found)
          != DP_OK)
        {
          dpcFailCall (call);
          continue;
        }

      for (DPSize j = 0; j < found.count; ++j)
        {
          dpcLogAdd (log, found.items[j].name);
        }

      dpInfoListFree (&found);
    }

  if (call->result == DPC_EXIT_OK)
    {
      call->result = dpcLogRun (log, args->lines, !args->noFollow);
    }

  dpcLogDestroy (log);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Executes a command for the control process as a whole. */
static DPStatus
dpcExecuteGlobal (DPCCall *call)
{
  const DPCArgs *args = call->args;
  switch (args->command)
    {
    case DPC_IMPORT:
      dpcAnnounce (call, "Importing", "from file", args->path);
      return dpClientLoad (call->client, args->path);
    case DPC_EXPORT:
      dpcAnnounce (call, "Exporting", "to file", args->path);
      return dpClientSave (call->client, args->path);
    case DPC_PERSIST:
      dpcAnnounce (call, "Persisting", "current processes", NULL);
      return dpClientSave (call->client, NULL);
    default:
      dpcAnnounce (call, "Shutting down", "control process", NULL);
      return dpClientShutdown (call->client,
                               args->wait ? args->timeout * 1000 : 0);
    }
}

static DPVoid
dpcExecuteCall (DPCCall *call)
{
  switch (call->args->command)
    {
    case DPC_LOG:
      dpcFollow (call);
      return;

    case DPC_IMPORT:
    case DPC_EXPORT:
    case DPC_PERSIST:
    case DPC_KILL:
      if (dpcExecuteGlobal (call) != DP_OK)
        {
          dpcFailCall (call);
        }
      return;

    default:
      break;
    }

  call->list.changes = call->args->command == DPC_RELOAD;
  dpcListBegin (&call->list);
  if (call->args->command == DPC_CREATE)
    {
      dpcCreate (call);
    }
  else if (call->args->command == DPC_RELOAD)
    {
      dpcReload (call);
    }
  else if (call->args->all)
    {
      dpcApplyAll (call);
    }
  else
    {
      dpcApplyEach (call);
    }

  // Also after a failure, so that the output stays well-formed.
  dpcListEnd (&call->list);
}

DPCExit
dpcExecute (const DPCArgs *args, const DPChar *workdir)
{
  DPCCall call = { .args = args, .workdir = workdir };
  call.list.format = args->format;
  call.list.workdir = workdir;
  call.client = dpClientInit ();
  if (!call.client)
    {
      dpcPrintErr ("error: Out of memory\n");

      return DPC_EXIT_FAILURE;
    }

  if (dpClientOpen (call.client, workdir) == DP_OK)
    {
      dpcExecuteCall (&call);
    }
  else
    {
      dpcFailCall (&call);
    }

  dpClientDestroy (call.client);

  return call.result;
}
