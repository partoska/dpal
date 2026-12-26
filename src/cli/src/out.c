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

#include "out.h"
#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - JSON
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Every byte takes six characters at most. */
#define DPC_JSON_MAX(length) ((length) * 6 + 1)

/* Escapes a string for use between quotes. */
static DPVoid
dpcJsonEscape (const DPChar *str, DPChar *out)
{
  static const DPChar HEX[] = "0123456789abcdef";

  for (; *str != '\0'; ++str)
    {
      DPByte c = (DPByte)*str;
      if (c < 0x20)
        {
          *out++ = '\\';
          *out++ = 'u';
          *out++ = '0';
          *out++ = '0';
          *out++ = HEX[c >> 4];
          *out++ = HEX[c & 0x0f];
          continue;
        }

      if (c == '"' || c == '\\')
        {
          *out++ = '\\';
        }

      *out++ = *str;
    }

  *out = '\0';
}

/* Prints how a process ended the last time. */
static DPVoid
dpcPrintExit (const DPInfo *info)
{
  DPChar reason[DPC_JSON_MAX (DP_REASON_MAX)];
  dpcPrint (",\"lastExit\":");
  switch (info->exit)
    {
    case DP_EXIT_CODE:
      dpcPrint ("{\"code\":%d}", info->code);
      break;
    case DP_EXIT_SIGNAL:
      dpcPrint ("{\"signal\":%d}", info->code);
      break;
    case DP_EXIT_START:
      dpcJsonEscape (info->reason, reason);
      dpcPrint ("{\"error\":\"%s\"}", reason);
      break;
    default:
      dpcPrint ("null");
      break;
    }
}

static DPVoid
dpcPrintLog (const DPCList *list, const DPInfo *info, const DPChar *key,
             DPOutput output)
{
  DPChar path[DP_PATH_MAX];
  if (dpLogPath (list->workdir, info->name, output, path, sizeof (path))
      == DP_OK)
    {
      DPChar text[DPC_JSON_MAX (DP_PATH_MAX)];
      dpcJsonEscape (path, text);
      dpcPrint (",\"%s\":\"%s\"", key, text);
    }
}

static const DPChar *
dpcPhase (DPState state)
{
  switch (state)
    {
    case DP_STOPPED:
      return "stopped";
    case DP_RUNNING:
      return "running";
    case DP_STOPPING:
      return "stopping";
    case DP_WAITING:
      return "waiting";
    case DP_REMOVING:
      return "removing";
    }

  return "unknown";
}

/* Names a change for programs. */
static const DPChar *
dpcChangeName (DPChangeKind kind)
{
  switch (kind)
    {
    case DP_CHANGE_ADD:
      return "add";
    case DP_CHANGE_UPDATE:
      return "update";
    case DP_CHANGE_RESTART:
      return "restart";
    case DP_CHANGE_REMOVE:
      return "remove";
    }

  return "unknown";
}

/* Prints a process, and what happens to it unless that is NULL. */
static DPVoid
dpcListAddJson (DPCList *list, const DPInfo *info, const DPChar *change)
{
  // Names consist of characters that need no escaping.
  dpcPrint ("%s  {\"id\":%d,\"name\":\"%s\",\"state\":\"%s\",\"pid\":%d,"
            "\"restarts\":%u,\"phase\":\"%s\",\"uptime\":%llu",
            list->count > 0 ? ",\n" : "", info->id, info->name,
            info->state == DP_STOPPED ? "stopped" : "running", info->pid,
            info->restarts, dpcPhase (info->state), info->uptime);
  dpcPrintExit (info);
  dpcPrintLog (list, info, "stdout", DP_STDOUT);
  dpcPrintLog (list, info, "stderr", DP_STDERR);
  if (change)
    {
      dpcPrint (",\"change\":\"%s\"", change);
    }

  dpcPrint ("}");
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPBool
dpcFormatFind (const DPChar *name, DPCFormat *format)
{
  static const DPChar *const names[] = {
    [DPC_FORMAT_PLAIN] = "plain",
    [DPC_FORMAT_JSON] = "json",
    [DPC_FORMAT_CSV] = "csv",
    [DPC_FORMAT_ONE] = "one",
  };

  for (DPSize i = 0; i < DP_COUNTOF (names); ++i)
    {
      if (dpcStrEqual (name, names[i]))
        {
          *format = (DPCFormat)i;

          return DP_TRUE;
        }
    }

  return DP_FALSE;
}

/* Names a failure for programs. */
static const DPChar *
dpcErrorName (DPStatus status)
{
  switch (status)
    {
    case DP_EARG:
      return "invalid";
    case DP_EMEM:
      return "memory";
    case DP_ESYNTAX:
      return "syntax";
    case DP_EEXIST:
      return "exists";
    case DP_EMISSING:
      return "not_found";
    case DP_EACTIVE:
      return "active";
    case DP_ESTART:
      return "start";
    case DP_ETAKEN:
      return "taken";
    case DP_EOFFLINE:
      return "offline";
    case DP_EPROTO:
      return "protocol";
    case DP_ETIMEOUT:
      return "timeout";
    default:
      return "system";
    }
}

DPCExit
dpcReport (DPCFormat format, const DPError *error)
{
  if (format == DPC_FORMAT_JSON)
    {
      DPChar text[DPC_JSON_MAX (DP_ERROR_MAX)];
      dpcJsonEscape (error->message, text);
      dpcPrintErr ("{\"error\":\"%s\",\"message\":\"%s\"}\n",
                   dpcErrorName (error->status), text);
    }
  else
    {
      dpcPrintErr ("error: %s\n", error->message);
    }

  switch (error->status)
    {
    case DP_EOFFLINE:
      return DPC_EXIT_OFFLINE;
    case DP_EMISSING:
      return DPC_EXIT_MISSING;
    case DP_ETIMEOUT:
      return DPC_EXIT_TIMEOUT;
    default:
      return DPC_EXIT_FAILURE;
    }
}

DPVoid
dpcReportStart (DPCFormat format, const DPInfo *info)
{
  if (format == DPC_FORMAT_JSON)
    {
      DPChar reason[DPC_JSON_MAX (DP_REASON_MAX)];
      dpcJsonEscape (info->reason, reason);
      dpcPrintErr ("{\"error\":\"%s\",\"message\":\"%s: %s\"}\n",
                   dpcErrorName (DP_ESTART), info->name, reason);
    }
  else
    {
      dpcPrintErr ("error: %s: %s\n", info->name, info->reason);
    }
}

DPVoid
dpcListBegin (DPCList *list)
{
  if (list->format == DPC_FORMAT_JSON)
    {
      dpcPrint ("[\n");
    }
  else if (list->format == DPC_FORMAT_CSV)
    {
      dpcPrint ("id,name,state,pid,restarts%s\n",
                list->changes ? ",change" : "");
    }
}

static DPVoid
dpcListAddCsv (const DPInfo *info, const DPChar *change)
{
  dpcPrint ("%d,\"%s\",%s,%d,%u%s%s\n", info->id, info->name,
            info->state == DP_STOPPED ? "stopped" : "running", info->pid,
            info->restarts, change ? "," : "", change ? change : "");
}

DPVoid
dpcListAdd (DPCList *list, const DPInfo *info)
{
  switch (list->format)
    {
    case DPC_FORMAT_JSON:
      dpcListAddJson (list, info, NULL);
      break;
    case DPC_FORMAT_CSV:
      dpcListAddCsv (info, NULL);
      break;
    case DPC_FORMAT_ONE:
      dpcPrint ("%s\n", info->name);
      break;
    default:
      dpcPrint ("%4d: %-16s %-8s [ %6d ] %8u ↻\n", info->id, info->name,
                info->state == DP_STOPPED ? "STOPPED" : "RUNNING", info->pid,
                info->restarts);
      break;
    }

  ++list->count;
}

DPVoid
dpcListAddChange (DPCList *list, const DPChange *change, DPBool dryRun)
{
  static const DPChar *const verbs[] = {
    [DP_CHANGE_ADD] = "Add",
    [DP_CHANGE_UPDATE] = "Update",
    [DP_CHANGE_RESTART] = "Restart",
    [DP_CHANGE_REMOVE] = "Remove",
  };
  const DPChar *name = dpcChangeName (change->kind);
  switch (list->format)
    {
    case DPC_FORMAT_JSON:
      dpcListAddJson (list, &change->info, name);
      break;
    case DPC_FORMAT_CSV:
      dpcListAddCsv (&change->info, name);
      break;
    case DPC_FORMAT_ONE:
      dpcPrint ("%s\n", change->info.name);
      break;
    default:
      dpcPrint ("%s%s process: %s\n", dryRun ? "Would " : "",
                dryRun ? name : verbs[change->kind], change->info.name);
      break;
    }

  ++list->count;
}

DPVoid
dpcListEnd (DPCList *list)
{
  if (list->format == DPC_FORMAT_JSON)
    {
      dpcPrint (list->count > 0 ? "\n]\n" : "]\n");
    }
}
