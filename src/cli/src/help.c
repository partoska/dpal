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

#include "help.h"
#include "dpal.h"
#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Variables
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static const DPChar *const DPC_LOGO[] = {
  "",
  "   ___                                ___         __",
  "  / _ \\ ___ _ ___  __ _  ___   ___   / _ \\ ___ _ / /",
  " / // // _ `// -_)/  ' \\/ _ \\ / _ \\ / ___// _ `// /",
  "/____/ \\_,_/ \\__//_/_/_/\\___//_//_//_/    \\_,_//_/",
  "",
  "Daemon Pal v" DP_VERSION ", <https://lab.partoska.com/dpal>",
  "Copyright (C) 2024 Fabrika Charvat s.r.o.",
  "Licensed under the MIT License.",
  "",
};

/* Lines after the program name. */
static const DPChar *const DPC_USAGE[] = {
  "-C [-D workdir] [-i procs.ini] [-a] [--detach]",
  "[-D workdir] COMMAND [-w [--timeout seconds]] [-F format] -a | PROCESS...",
  "[-D workdir] -c PROGRAM [ARGUMENT...]",
  "[-D workdir] -i | -e procs.ini",
  "[-D workdir] --reload [--dry-run] [-i procs.ini] [-a] [-F format]",
  "[-D workdir] -p | -k [-w]",
  "[-D workdir] -L [-n lines] [--no-follow] -a | PROCESS...",
};

static const DPChar *const DPC_OPTIONS_HELP[] = {
  "",
  "General options:",
  "  -h/--help        Prints this help message.",
  "  -V/--version     Prints the version (also -v).",
  "  -D/--dir         Specifies working directory of the control process.",
  "                   Default: ${DPAL_HOME} and ${HOME}/.dpal.",
  "",
  "Control process mode options:",
  "  -C/--control     Starts control process.",
  "  -i/--ini         Utilizes a list of processes defined",
  "                   in the provided file.",
  "  -a/--auto-start  Automatically starts each process",
  "                   in the current list.",
  "  --detach         Runs in the background. Returns once commands can",
  "                   be executed.",
  "  -f/--force       Has no effect anymore; a crashed control process",
  "                   does not get in the way of a new one.",
  "",
  "Command executor mode options:",
  "  -c/--create      Adds a process that runs in the current directory.",
  "                   Everything that follows belongs to it.",
  "  -i/--import      Imports a list of processes from the file.",
  "  --reload         Makes the current process list the same as dpal.ini",
  "                   in workdir, or as the file of -i. Processes are",
  "                   matched by name: those missing from the file are",
  "                   stopped and removed, changed ones restarted if they",
  "                   run, new ones added (and started with -a). The rest",
  "                   is left alone.",
  "  --dry-run        Prints what --reload would do, and does nothing.",
  "  -e/--export      Exports a list of processes to the file.",
  "  -p/--persist     Permanently saves the current process list",
  "                   into workdir so the list is reloaded when",
  "                   the control process is launched again.",
  "  -k/--kill        Shuts down the control process.",
  "                   All controlled processes are stopped.",
  "  -a/--all         Applies the COMMAND to ALL processes.",
  "  -F/--format      Output format: plain (default), json, csv,",
  "                   or one (process names only, one per line). With json,",
  "                   errors are printed as JSON as well.",
  "  -w/--wait        Waits until the processes are started or stopped,",
  "                   or the control process has ended.",
  "  --timeout        Longest wait in seconds. Default: 30.",
  "",
  "  COMMAND(s):      Processes targeted by COMMAND can be specified",
  "                   either via NAME or ID (unless --all is used).",
  "  -l/--list        Lists all available processes.",
  "  -s/--start       Starts a process.",
  "  -t/--stop        Terminates a process and those it has started",
  "                   by sending SIGTERM (Ctrl-Break on Windows).",
  "  -r/--restart     Terminates and starts a process again.",
  "  -d/--delete      Removes a process from the list.",
  "  -L/--log         Prints the last lines of the process logs and",
  "                   follows them until interrupted. Each line is",
  "                   prefixed with the process name followed by",
  "                   '|' for stdout or '!' for stderr.",
  "",
  "Log command options:",
  "  -n/--lines       Number of last lines printed from each log.",
  "                   Default: 10.",
  "  --no-follow      Exits after printing the last lines.",
  "",
  "Exit codes:",
  "  0  Success",
  "  1  Failure",
  "  2  Invalid arguments",
  "  3  No control process is running",
  "  4  Process not found",
  "  5  Timeout of --wait",
  "",
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpcPrintLogo (DPVoid)
{
  for (DPSize i = 0; i < DP_COUNTOF (DPC_LOGO); ++i)
    {
      dpcPrint ("%s\n", DPC_LOGO[i]);
    }
}

DPVoid
dpcPrintHelp (const DPChar *program)
{
  dpcPrintLogo ();
  dpcPrint ("The Daemon Pal is a compact tool for process control. A control\n"
            "process runs and watches other processes, and commands tell it\n"
            "what to do. Start the control process first.\n"
            "\n"
            "Usage:\n");

  for (DPSize i = 0; i < DP_COUNTOF (DPC_USAGE); ++i)
    {
      dpcPrint ("  %s %s\n", program, DPC_USAGE[i]);
    }

  for (DPSize i = 0; i < DP_COUNTOF (DPC_OPTIONS_HELP); ++i)
    {
      dpcPrint ("%s\n", DPC_OPTIONS_HELP[i]);
    }
}
