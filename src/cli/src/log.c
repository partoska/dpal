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

#include "log.h"
#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Pause between two looks at the logs in milliseconds. */
#define DPC_POLL_PERIOD (200)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPCLog
{
  DPTail *tail;
  DPInt width; /* Of the longest name. */
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPBool
dpcLogLine (DPVoid *user, const DPChar *name, DPOutput output,
            const DPChar *line, DPSize size)
{
  const DPCLog *log = user;
  dpcPrint ("%-*s %c ", log->width, name, output == DP_STDOUT ? '|' : '!');
  dpcWrite (line, size);
  dpcPrint ("\n");

  return DP_TRUE;
}

DPCLog *
dpcLogInit (const DPChar *workdir)
{
  DPCLog *log = dpcMemZalloc (1, sizeof (*log));
  if (!log)
    {
      return NULL;
    }

  log->tail = dpTailInit (workdir, dpcLogLine, log);
  if (!log->tail)
    {
      dpcMemFree (log);

      return NULL;
    }

  return log;
}

DPVoid
dpcLogDestroy (DPCLog *log)
{
  dpTailDestroy (log->tail);
  dpcMemFree (log);
}

DPVoid
dpcLogAdd (DPCLog *log, const DPChar *name)
{
  DPInt width = (DPInt)dpcStrLen (name);
  log->width = width > log->width ? width : log->width;
  dpTailAdd (log->tail, name);
}

DPCExit
dpcLogRun (DPCLog *log, DPDword lines, DPBool follow)
{
  DPStatus status = dpTailStart (log->tail, lines);
  while (follow && status == DP_OK && dpcFlush ())
    {
      dpcSleep (DPC_POLL_PERIOD);
      status = dpTailPoll (log->tail);
    }

  if (status == DP_OK)
    {
      status = dpTailFlush (log->tail);
    }

  return status == DP_OK
             ? DPC_EXIT_OK
             : dpcReport (DPC_FORMAT_PLAIN, dpTailError (log->tail));
}
