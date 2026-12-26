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

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Variables
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid (*dpcInterruptHandler) (DPVoid);

/* Pipe to the program in the foreground, or -1. */
static DPInt dpcReadyFd = -1;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpcOutputInit (DPVoid)
{
  // Files opened later must not take the numbers of standard streams that
  // the caller has closed.
  DPInt fd;
  do
    {
      fd = open ("/dev/null", O_RDWR);
    }
  while (fd >= 0 && fd <= STDERR_FILENO);

  if (fd >= 0)
    {
      close (fd);
    }
}

DPChar **
dpcArguments (DPInt *argc, DPChar *argv[])
{
  DP_UNUSED (argc);

  return argv;
}

DPVoid
dpcSleep (DPDword msec)
{
  struct timespec left;
  left.tv_sec = msec / 1000;
  left.tv_nsec = (DPLong)(msec % 1000) * 1000000;
  nanosleep (&left, NULL);
}

DPBool
dpcCurrentDir (DPChar *out, DPSize size)
{
  return getcwd (out, size) != NULL;
}

static DPVoid
dpcInterrupt (DPInt sig)
{
  DP_UNUSED (sig);
  dpcInterruptHandler ();
}

DPVoid
dpcOnInterrupt (DPVoid (*handler) (DPVoid))
{
  static const DPInt signals[] = { SIGINT, SIGTERM, SIGHUP };

  dpcInterruptHandler = handler;
  for (DPSize i = 0; i < DP_COUNTOF (signals); ++i)
    {
      // Those ignored stay so: nohup and shells do that on purpose.
      struct sigaction action;
      sigaction (signals[i], NULL, &action);
      if (action.sa_handler != SIG_IGN)
        {
          action.sa_handler = dpcInterrupt;
          action.sa_flags = SA_RESTART;
          sigemptyset (&action.sa_mask);
          sigaction (signals[i], &action, NULL);
        }
    }

  signal (SIGPIPE, SIG_IGN);
}

/* Exits as soon as the program in the background is ready or has ended. */
static DPVoid
dpcDetachAwait (DPInt fd, pid_t pid)
{
  DPChar ready;
  ssize_t got;
  do
    {
      got = read (fd, &ready, 1);
    }
  while (got < 0 && errno == EINTR);

  if (got == 1)
    {
      _exit (EXIT_SUCCESS);
    }

  DPInt status = 0;
  waitpid (pid, &status, 0);
  _exit (WIFEXITED (status) && WEXITSTATUS (status) != 0 ? WEXITSTATUS (status)
                                                         : EXIT_FAILURE);
}

DPBool
dpcDetach (DPInt argc, DPChar *argv[])
{
  DP_UNUSED (argc);
  DP_UNUSED (argv);

  DPInt fds[2];
  if (!dpcFlush () || pipe (fds) != 0)
    {
      return DP_FALSE;
    }

  pid_t pid = fork ();
  if (pid < 0)
    {
      close (fds[0]);
      close (fds[1]);

      return DP_FALSE;
    }

  if (pid > 0)
    {
      close (fds[1]);
      dpcDetachAwait (fds[0], pid);
    }

  close (fds[0]);
  setsid ();
  fcntl (fds[1], F_SETFD, FD_CLOEXEC);
  dpcReadyFd = fds[1];

  return DP_TRUE;
}

DPVoid
dpcDetachReady (DPVoid)
{
  if (dpcReadyFd < 0)
    {
      return;
    }

  dpcFlush ();
  DPInt null = open ("/dev/null", O_RDWR);
  if (null >= 0)
    {
      dup2 (null, STDIN_FILENO);
      dup2 (null, STDOUT_FILENO);
      dup2 (null, STDERR_FILENO);
      close (null);
    }

  ssize_t written = write (dpcReadyFd, "", 1);
  DP_UNUSED (written);
  close (dpcReadyFd);
  dpcReadyFd = -1;
}
