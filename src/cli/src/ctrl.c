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

#include "ctrl.h"
#include "help.h"
#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Variables
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* A signal handler gets no arguments. */
static DPManager *dpcManager;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpcInterrupted (DPVoid)
{
  dpShutdown (dpcManager);
}

static DPVoid
dpcLogMessage (DPVoid *user, DPLogLevel level, const DPChar *message)
{
  DP_UNUSED (user);
  if (level == DP_LOG_WARNING)
    {
      dpcPrintErr ("warning: %s\n", message);
    }
  else
    {
      dpcPrint ("%s\n", message);
      dpcFlush ();
    }
}

static DPVoid
dpcStartAll (DPManager *manager)
{
  // Failures are logged by the manager, which tries again.
  DPInfo info;
  for (DPSize i = 0; dpAt (manager, i, &info); ++i)
    {
      dpStart (manager, info.id);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPCExit
dpcControl (const DPCArgs *args, const DPChar *workdir)
{
  DPManager *manager = dpInit (workdir);
  if (!manager)
    {
      dpcPrintErr ("error: Cannot initialize the control process\n");

      return DPC_EXIT_FAILURE;
    }

  dpLogSetHandler (manager, dpcLogMessage, NULL);

  // The directory is taken first, so that a second control process does not
  // touch anything.
  DPStatus status = dpServe (manager);
  if (status == DP_OK)
    {
      status = dpLoad (manager, args->path);
    }

  if (status == DP_OK)
    {
      dpcManager = manager;
      dpcOnInterrupt (dpcInterrupted);
      if (!args->detach)
        {
          dpcPrintLogo ();
        }

      dpcPrint ("Spawned new Daemon Pal control process ...\n"
                "Working directory: %s\n",
                workdir);
      if (args->all)
        {
          dpcStartAll (manager);
        }

      dpcFlush ();
      dpcDetachReady ();
      while (dpRun (manager, -1))
        {
        }

      status = dpError (manager)->status;
    }

  DPCExit result = status == DP_OK
                       ? DPC_EXIT_OK
                       : dpcReport (DPC_FORMAT_PLAIN, dpError (manager));
  if (dpcManager)
    {
      dpcPrint ("Exiting Daemon Pal control process. Bye!\n");
    }

  dpDestroy (manager);

  return result;
}
