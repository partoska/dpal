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

#include <stdio.h>

#include "plat/child.h"
#include "plat/common.h"
#include "plat/system.h"
#include "plat/win32/command.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_PIPE_NAME_MAX (64)
#define DP_PIPE_BUFFER (16384)

/* What a killed process reports as the signal, as on other systems. */
#define DP_SIGNAL_KILL (9)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPChild
{
  DWORD pid;
  HANDLE process;
  HANDLE group; /* Job object with the processes it starts. */
  HANDLE wait;  /* Wakes the loop at the end of the process. */
  HANDLE input; /* Kept open, or it would see the end of its input. */
  DPBool console;
  DPBool killed;
  DPStream *outputs[2];
};

/* Ends of the pipes a process gets: input, output, error. */
typedef struct DPChildEnds
{
  HANDLE handles[3];
} DPChildEnds;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Pipes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Opens a pipe that a process writes to. Only pipes with a name can be read
 * in the background. */
static DPInt
dpOutputOpen (DPLoop *loop, DPStream **stream, HANDLE *end)
{
  static volatile LONG serial;

  WCHAR name[DP_PIPE_NAME_MAX];
  swprintf (name, DP_COUNTOF (name), L"\\\\.\\pipe\\dpal-out-%lu-%ld",
            GetCurrentProcessId (), InterlockedIncrement (&serial));

  HANDLE pipe = CreateNamedPipeW (name,
                                  PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED
                                      | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                  PIPE_TYPE_BYTE | PIPE_READMODE_BYTE
                                      | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                  1, 0, DP_PIPE_BUFFER, 0, NULL);
  if (pipe == INVALID_HANDLE_VALUE)
    {
      return (DPInt)GetLastError ();
    }

  // The end of the process works like any other file.
  SECURITY_ATTRIBUTES inherit = { sizeof (inherit), NULL, TRUE };
  *end = CreateFileW (name, GENERIC_WRITE | FILE_READ_ATTRIBUTES, 0, &inherit,
                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (*end == INVALID_HANDLE_VALUE)
    {
      DPInt code = (DPInt)GetLastError ();
      CloseHandle (pipe);

      return code;
    }

  *stream = dpStreamInit (loop, pipe);

  return *stream ? 0 : ERROR_NOT_ENOUGH_MEMORY;
}

static DPInt
dpPipesOpen (DPChild *child, DPLoop *loop, DPChildEnds *ends)
{
  if (!CreatePipe (&ends->handles[0], &child->input, NULL, 0)
      || !SetHandleInformation (ends->handles[0], HANDLE_FLAG_INHERIT,
                                HANDLE_FLAG_INHERIT))
    {
      return (DPInt)GetLastError ();
    }

  DPInt code = 0;
  for (DPSize i = 0; i < DP_COUNTOF (child->outputs) && code == 0; ++i)
    {
      code = dpOutputOpen (loop, &child->outputs[i], &ends->handles[i + 1]);
    }

  return code;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Process
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Creates a process that has the given files and no others. It does not run
 * yet. */
static DPInt
dpProcessCreate (PROCESS_INFORMATION *process, DPCommand *command,
                 const WCHAR *dir, DPChildEnds *ends, DPBool console)
{
  SIZE_T size = 0;
  InitializeProcThreadAttributeList (NULL, 1, 0, &size);
  LPPROC_THREAD_ATTRIBUTE_LIST attributes = dpMemZalloc (size);
  if (!attributes)
    {
      return ERROR_NOT_ENOUGH_MEMORY;
    }

  STARTUPINFOEXW startup = { 0 };
  startup.StartupInfo.cb = sizeof (startup);
  startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  startup.StartupInfo.hStdInput = ends->handles[0];
  startup.StartupInfo.hStdOutput = ends->handles[1];
  startup.StartupInfo.hStdError = ends->handles[2];
  startup.lpAttributeList = attributes;

  // The group is for Ctrl-Break. Without a console to share there would be
  // a new window for every process.
  DWORD flags = CREATE_SUSPENDED | CREATE_NEW_PROCESS_GROUP
                | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT
                | (console ? 0 : CREATE_NO_WINDOW);

  DPInt code = 0;
  if (!InitializeProcThreadAttributeList (attributes, 1, 0, &size))
    {
      code = (DPInt)GetLastError ();
      dpMemFree (attributes);

      return code;
    }

  if (!UpdateProcThreadAttribute (
          attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, ends->handles,
          sizeof (ends->handles), NULL, NULL)
      || !CreateProcessW (command->program, command->line, NULL, NULL, TRUE,
                          flags, command->envs, dir, &startup.StartupInfo,
                          process))
    {
      code = (DPInt)GetLastError ();
    }

  DeleteProcThreadAttributeList (attributes);
  dpMemFree (attributes);

  return code;
}

static VOID CALLBACK
dpProcessEnded (PVOID loop, BOOLEAN timedOut)
{
  DP_UNUSED (timedOut);
  dpLoopWake (loop);
}

/* Puts a new process in its group and lets it run. */
static DPInt
dpProcessRun (DPChild *child, DPLoop *loop, HANDLE thread)
{
  child->group = CreateJobObjectW (NULL, NULL);
  if (!child->group || !AssignProcessToJobObject (child->group, child->process)
      || !RegisterWaitForSingleObject (
          &child->wait, child->process, dpProcessEnded, loop, INFINITE,
          WT_EXECUTEONLYONCE | WT_EXECUTEINWAITTHREAD)
      || ResumeThread (thread) == (DWORD)-1)
    {
      DPInt code = (DPInt)GetLastError ();
      TerminateProcess (child->process, 1);

      return code;
    }

  return 0;
}

static DPInt
dpProcessStart (DPChild *child, DPLoop *loop, DPCommand *command,
                const DPChar *dir, DPChildEnds *ends)
{
  DPInt code = 0;
  WCHAR *wideDir = dpWide (dir, &code);
  if (!wideDir)
    {
      return code;
    }

  PROCESS_INFORMATION process = { 0 };
  child->console = GetConsoleCP () != 0;
  code = dpProcessCreate (&process, command, wideDir, ends, child->console);
  dpMemFree (wideDir);
  if (code == 0)
    {
      child->pid = process.dwProcessId;
      child->process = process.hProcess;
      code = dpProcessRun (child, loop, process.hThread);
      CloseHandle (process.hThread);
    }

  return code;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPInt
dpChildStart (DPChild **child, DPLoop *loop, const DPSpec *spec,
              const DPChar *dir, DPBool *inDir)
{
  DPInt code = dpDirCheck (dir);
  *inDir = code != 0;
  if (code != 0)
    {
      return code;
    }

  DPChild *started = dpMemZalloc (sizeof (*started));
  if (!started)
    {
      return ERROR_NOT_ENOUGH_MEMORY;
    }

  DPCommand command;
  DPChildEnds ends = { { NULL, NULL, NULL } };
  code = dpCommandInit (&command, spec, dir);
  if (code == 0)
    {
      code = dpPipesOpen (started, loop, &ends);
    }

  if (code == 0)
    {
      code = dpProcessStart (started, loop, &command, dir, &ends);
    }

  // The end of the output shows only once nobody else has these open.
  for (DPSize i = 0; i < DP_COUNTOF (ends.handles); ++i)
    {
      dpHandleClose (ends.handles[i]);
    }

  dpCommandFree (&command);
  if (code != 0)
    {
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
  DWORD result = 0;
  if (WaitForSingleObject (child->process, 0) != WAIT_OBJECT_0
      || !GetExitCodeProcess (child->process, &result))
    {
      return DP_FALSE;
    }

  *exit = child->killed ? DP_EXIT_SIGNAL : DP_EXIT_CODE;
  *code = child->killed ? DP_SIGNAL_KILL : (DPInt)result;

  return DP_TRUE;
}

DPInt
dpChildStop (DPChild *child)
{
  // Ctrl-Break needs a console that both share. Without one there is no way
  // to ask, so nothing is gained by waiting.
  return child->console
                 && GenerateConsoleCtrlEvent (CTRL_BREAK_EVENT, child->pid)
             ? 0
             : dpChildKill (child);
}

DPInt
dpChildKill (DPChild *child)
{
  child->killed = DP_TRUE;

  return TerminateJobObject (child->group, 1) ? 0 : (DPInt)GetLastError ();
}

DPVoid
dpChildRelease (DPChild *child)
{
  if (!child)
    {
      return;
    }

  if (child->wait)
    {
      // Also waits for a wake-up in progress.
      UnregisterWaitEx (child->wait, INVALID_HANDLE_VALUE);
    }

  for (DPSize i = 0; i < DP_COUNTOF (child->outputs); ++i)
    {
      dpStreamClose (child->outputs[i]);
    }

  dpHandleClose (child->input);
  dpHandleClose (child->process);
  dpHandleClose (child->group);
  dpMemFree (child);
}
