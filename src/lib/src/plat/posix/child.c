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
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __APPLE__
#include <crt_externs.h>
#endif

#include "plat/child.h"
#include "plat/common.h"
#include "plat/posix/posix.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* The global variable is out of reach of shared libraries on macOS. */
#ifdef __APPLE__
#define DP_ENVIRON (*_NSGetEnviron ())
#else
extern DPChar **environ;
#define DP_ENVIRON environ
#endif

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPChild
{
  pid_t pid;
  DPBool ended;
  DPInt input; /* Kept open, or the child would see the end of its input. */
  DPStream *outputs[2];
};

/* Pipes between this process and a child, read end first. */
typedef struct DPChildPipes
{
  DPInt input[2];
  DPInt outputs[2][2];
  DPInt failure[2]; /* Closed by a successful exec, else tells why. */
} DPChildPipes;

/* Why a child did not get to run its program. */
typedef struct DPChildFailure
{
  DPInt code;
  DPBool inDir;
} DPChildFailure;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpPipesClose (DPChildPipes *pipes)
{
  DPInt *fds = (DPInt *)pipes;
  for (DPSize i = 0; i < sizeof (*pipes) / sizeof (*fds); ++i)
    {
      dpFdClose (fds[i]);
      fds[i] = -1;
    }
}

static DPInt
dpPipesOpen (DPChildPipes *pipes)
{
  memset (pipes, 0xff, sizeof (*pipes));

  DPInt *each[]
      = { pipes->input, pipes->outputs[0], pipes->outputs[1], pipes->failure };
  for (DPSize i = 0; i < DP_COUNTOF (each); ++i)
    {
      DPInt fds[2];
      DPInt code = dpFdPipe (fds);
      if (code != 0)
        {
          dpPipesClose (pipes);

          return code;
        }

      each[i][0] = fds[0];
      each[i][1] = fds[1];
    }

  return 0;
}

/* Tells whether a variable "NAME=value" is among others. */
static DPBool
dpEnvHas (const DPChar *const *envs, const DPChar *variable)
{
  const DPChar *equals = strchr (variable, '=');
  DPSize length = equals ? (DPSize)(equals - variable) + 1 : strlen (variable);
  for (; envs && *envs; ++envs)
    {
      if (strncmp (*envs, variable, length) == 0)
        {
          return DP_TRUE;
        }
    }

  return DP_FALSE;
}

/* Merges variables into the environment of this process. The array is new,
 * the strings are not. */
static DPChar **
dpEnvMerge (const DPChar *const *envs)
{
  DPSize count = 1;
  for (DPSize i = 0; DP_ENVIRON && DP_ENVIRON[i]; ++i)
    {
      ++count;
    }

  for (DPSize i = 0; envs && envs[i]; ++i)
    {
      ++count;
    }

  DPChar **merged = dpMemZalloc (count * sizeof (*merged));
  if (!merged)
    {
      return NULL;
    }

  DPSize next = 0;
  for (DPSize i = 0; DP_ENVIRON && DP_ENVIRON[i]; ++i)
    {
      if (!dpEnvHas (envs, DP_ENVIRON[i]))
        {
          merged[next++] = DP_ENVIRON[i];
        }
    }

  for (DPSize i = 0; envs && envs[i]; ++i)
    {
      // Of variables given twice, the last one counts.
      if (!dpEnvHas (envs + i + 1, envs[i]))
        {
          merged[next++] = (DPChar *)envs[i];
        }
    }

  return merged;
}

/* Turns the forked process into the program; it never returns. Only calls
 * that are safe in the child of a process with threads are made. */
static DPVoid
dpChildExec (const DPChildPipes *pipes, const DPSpec *spec, const DPChar *dir,
             DPChar **envs)
{
  // A group of its own, so that signals reach what the program starts too.
  setpgid (0, 0);

  sigset_t none;
  sigemptyset (&none);
  sigprocmask (SIG_SETMASK, &none, NULL);
  signal (SIGPIPE, SIG_DFL);

  DPChildFailure failure = { 0, DP_FALSE };
  if (dup2 (pipes->input[0], STDIN_FILENO) >= 0
      && dup2 (pipes->outputs[DP_STDOUT][1], STDOUT_FILENO) >= 0
      && dup2 (pipes->outputs[DP_STDERR][1], STDERR_FILENO) >= 0)
    {
      if (chdir (dir) == 0)
        {
          // The search for the program uses the PATH of the new environment.
          DP_ENVIRON = envs;
          execvp (spec->app, (DPChar *const *)spec->args);
        }
      else
        {
          failure.inDir = DP_TRUE;
        }
    }

  failure.code = errno;
  ssize_t written = write (pipes->failure[1], &failure, sizeof (failure));
  DP_UNUSED (written);
  _exit (127);
}

/* Waits until the child runs its program or has failed to. */
static DPChildFailure
dpChildAwaitExec (DPInt fd)
{
  DPChildFailure failure = { 0, DP_FALSE };
  ssize_t got;
  do
    {
      got = read (fd, &failure, sizeof (failure));
    }
  while (got < 0 && errno == EINTR);

  return failure;
}

/* Hands the ends of the pipes that belong to this process to the child
 * object. */
static DPInt
dpChildAdopt (DPChild *child, DPLoop *loop, DPChildPipes *pipes)
{
  child->input = pipes->input[1];
  pipes->input[1] = -1;

  for (DPSize i = 0; i < DP_COUNTOF (child->outputs); ++i)
    {
      DPInt fd = pipes->outputs[i][0];
      pipes->outputs[i][0] = -1;
      dpFdSetup (fd, DP_FALSE);
      child->outputs[i] = dpStreamInit (loop, fd);
      if (!child->outputs[i])
        {
          return ENOMEM;
        }
    }

  return 0;
}

static DPInt
dpChildSignalGroup (const DPChild *child, DPInt sig)
{
  return kill (-child->pid, sig) == 0 ? 0 : errno;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPInt
dpChildStart (DPChild **child, DPLoop *loop, const DPSpec *spec,
              const DPChar *dir, DPBool *inDir)
{
  *inDir = DP_FALSE;

  DPChildPipes pipes;
  DPInt code = dpPipesOpen (&pipes);
  if (code != 0)
    {
      return code;
    }

  // Everything that can fail comes before the fork.
  DPChild *started = dpMemZalloc (sizeof (*started));
  DPChar **envs = dpEnvMerge (spec->envs);
  code = started && envs ? dpChildAdopt (started, loop, &pipes) : ENOMEM;
  if (code == 0)
    {
      started->pid = fork ();
      if (started->pid == 0)
        {
          dpChildExec (&pipes, spec, dir, envs);
        }

      code = started->pid < 0 ? errno : 0;
    }

  if (code == 0)
    {
      // Set on both sides, so it is in place whoever comes first.
      setpgid (started->pid, started->pid);

      dpFdClose (pipes.failure[1]);
      pipes.failure[1] = -1;
      DPChildFailure failure = dpChildAwaitExec (pipes.failure[0]);
      code = failure.code;
      *inDir = failure.inDir;
      if (code != 0)
        {
          waitpid (started->pid, NULL, 0);
        }
    }

  dpPipesClose (&pipes);
  dpMemFree (envs);

  if (code != 0)
    {
      if (started)
        {
          started->pid = 0;
        }

      dpChildRelease (started);

      return code;
    }

  *child = started;

  return 0;
}

DPInt
dpChildPid (const DPChild *child)
{
  return (DPInt)child->pid;
}

DPStream *
dpChildOutput (const DPChild *child, DPOutput output)
{
  return child->outputs[output];
}

DPBool
dpChildEnded (DPChild *child, DPExit *exit, DPInt *code)
{
  // The child is only looked at here. Until dpChildRelease() it keeps its
  // identifier, so that signals cannot hit a stranger.
  siginfo_t info;
  memset (&info, 0, sizeof (info));
  if (waitid (P_PID, (id_t)child->pid, &info, WEXITED | WNOHANG | WNOWAIT) != 0
      || info.si_pid == 0)
    {
      return DP_FALSE;
    }

  child->ended = DP_TRUE;
  *exit = info.si_code == CLD_EXITED ? DP_EXIT_CODE : DP_EXIT_SIGNAL;
  *code = info.si_status;

  return DP_TRUE;
}

DPInt
dpChildStop (DPChild *child)
{
  return dpChildSignalGroup (child, SIGTERM);
}

DPInt
dpChildKill (DPChild *child)
{
  return dpChildSignalGroup (child, SIGKILL);
}

DPVoid
dpChildRelease (DPChild *child)
{
  if (!child)
    {
      return;
    }

  if (child->ended)
    {
      waitpid (child->pid, NULL, 0);
    }

  for (DPSize i = 0; i < DP_COUNTOF (child->outputs); ++i)
    {
      dpStreamClose (child->outputs[i]);
    }

  dpFdClose (child->input);
  dpMemFree (child);
}
