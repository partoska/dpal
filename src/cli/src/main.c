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

#include "arg.h"
#include "cmd.h"
#include "ctrl.h"
#include "help.h"
#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPCExit
dpcRun (const DPCArgs *args, DPInt argc, DPChar *argv[])
{
  DPChar workdir[DP_PATH_MAX];
  DPError error;
  if (dpWorkdir (args->dir, workdir, sizeof (workdir), &error) != DP_OK)
    {
      return dpcReport (args->format, &error);
    }

  if (args->command != DPC_CONTROL)
    {
      return dpcExecute (args, workdir);
    }

  if (args->detach && !dpcDetach (argc, argv))
    {
      dpcPrintErr ("error: Cannot continue in the background\n");

      return DPC_EXIT_FAILURE;
    }

  return dpcControl (args, workdir);
}

DPInt
main (DPInt argc, DPChar *argv[])
{
  dpcOutputInit ();
  argv = dpcArguments (&argc, argv);

  DPCArgs args;
  const DPChar *problem = dpcArgParse (&args, argc, argv);
  if (problem)
    {
      dpcPrintErr ("error: %s\n", problem);
      dpcPrintErr ("Usage: %s -h\n", argv[0]);

      return DPC_EXIT_USAGE;
    }

  DPCExit result = DPC_EXIT_OK;
  switch (args.command)
    {
    case DPC_HELP:
      dpcPrintHelp (argv[0]);
      break;
    case DPC_VERSION:
      dpcPrint ("dpal %s\n", DP_VERSION);
      break;
    default:
      result = dpcRun (&args, argc, argv);
      break;
    }

  return dpcFlush () || result != DPC_EXIT_OK ? result : DPC_EXIT_FAILURE;
}
