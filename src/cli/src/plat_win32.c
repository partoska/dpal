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

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>

#include <fcntl.h>
#include <io.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>

#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Tells the program in the background the name of the event to set. */
#define DPC_READY_ENV L"DPAL_DETACH_READY"

/* Most output of the program in the background that is passed on. */
#define DPC_OUTPUT_MAX (16384)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Variables
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static UINT dpcConsolePage;
static DPVoid (*dpcInterruptHandler) (DPVoid);

/* Set by dpcDetachReady(); NULL in the foreground. */
static HANDLE dpcReadyEvent;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Start
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpcConsoleRestore (DPVoid)
{
  SetConsoleOutputCP (dpcConsolePage);
}

DPVoid
dpcOutputInit (DPVoid)
{
  // Text mode would turn LF into CRLF.
  _setmode (_fileno (stdout), _O_BINARY);
  _setmode (_fileno (stderr), _O_BINARY);

  // A console shows the UTF-8 it is given only in its UTF-8 code page; the
  // one it had comes back at exit, so the shell keeps its own. Without a
  // console the page reads as 0 and nothing changes.
  UINT page = GetConsoleOutputCP ();
  if (page != 0 && page != CP_UTF8 && SetConsoleOutputCP (CP_UTF8))
    {
      dpcConsolePage = page;
      atexit (dpcConsoleRestore);
    }
}

/* Converts to a new UTF-8 string, or returns NULL. */
static DPChar *
dpcNarrow (const WCHAR *text)
{
  DPInt size = WideCharToMultiByte (CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
  DPChar *out = size > 0 ? dpcMemZalloc ((DPSize)size, 1) : NULL;
  if (out)
    {
      WideCharToMultiByte (CP_UTF8, 0, text, -1, out, size, NULL, NULL);
    }

  return out;
}

DPChar **
dpcArguments (DPInt *argc, DPChar *argv[])
{
  // main() gets them in a code page that lacks most characters.
  DPInt count = 0;
  WCHAR **wide = CommandLineToArgvW (GetCommandLineW (), &count);
  DPChar **args
      = wide ? dpcMemZalloc ((DPSize)count + 1, sizeof (*args)) : NULL;
  for (DPInt i = 0; args && i < count; ++i)
    {
      args[i] = dpcNarrow (wide[i]);
      if (!args[i])
        {
          args = NULL;
        }
    }

  LocalFree (wide);
  if (!args)
    {
      return argv;
    }

  *argc = count;

  return args;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Process
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpcSleep (DPDword msec)
{
  Sleep (msec);
}

DPBool
dpcCurrentDir (DPChar *out, DPSize size)
{
  WCHAR path[4096];
  DWORD length = GetCurrentDirectoryW (DP_COUNTOF (path), path);

  return length > 0 && length < DP_COUNTOF (path)
         && WideCharToMultiByte (CP_UTF8, 0, path, -1, out, (DPInt)size, NULL,
                                 NULL)
                > 0;
}

static BOOL WINAPI
dpcInterrupt (DWORD event)
{
  dpcInterruptHandler ();
  if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT)
    {
      // The window is closed or the system goes down. Returning would end
      // the program, so the rest of the time is left to the main thread.
      Sleep (INFINITE);
    }

  return TRUE;
}

DPVoid
dpcOnInterrupt (DPVoid (*handler) (DPVoid))
{
  dpcInterruptHandler = handler;
  SetConsoleCtrlHandler (dpcInterrupt, TRUE);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Background
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Runs this program again, without a window. It gets the given handles as its
 * standard output and error, and inherits nothing else. */
static DPBool
dpcRespawn (PROCESS_INFORMATION *process, HANDLE outputs[2])
{
  WCHAR program[4096];
  DWORD length = GetModuleFileNameW (NULL, program, DP_COUNTOF (program));
  WCHAR *line = _wcsdup (GetCommandLineW ());
  SIZE_T size = 0;
  InitializeProcThreadAttributeList (NULL, 1, 0, &size);
  LPPROC_THREAD_ATTRIBUTE_LIST attributes = dpcMemZalloc (1, size);

  STARTUPINFOEXW startup = { 0 };
  startup.StartupInfo.cb = sizeof (startup);
  startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  startup.StartupInfo.hStdOutput = outputs[0];
  startup.StartupInfo.hStdError = outputs[1];
  startup.lpAttributeList = attributes;

  DPBool success
      = length > 0 && length < DP_COUNTOF (program) && line && attributes
        && InitializeProcThreadAttributeList (attributes, 1, 0, &size);
  if (success)
    {
      success = UpdateProcThreadAttribute (
                    attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, outputs,
                    2 * sizeof (*outputs), NULL, NULL)
                && CreateProcessW (program, line, NULL, NULL, TRUE,
                                   CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP
                                       | EXTENDED_STARTUPINFO_PRESENT,
                                   NULL, NULL, &startup.StartupInfo, process);
      DeleteProcThreadAttributeList (attributes);
    }

  dpcMemFree (attributes);
  free (line);

  return success;
}

/* Exits as soon as the program in the background is ready or has ended. */
static DPVoid
dpcDetachAwait (HANDLE process, HANDLE ready, HANDLE input)
{
  // The output ends in both cases.
  static DPChar text[DPC_OUTPUT_MAX];
  DPChar rest[256];
  DWORD size = 0;
  DWORD got = 0;
  while (ReadFile (input, size < sizeof (text) ? text + size : rest,
                   size < sizeof (text) ? (DWORD)sizeof (text) - size
                                        : (DWORD)sizeof (rest),
                   &got, NULL))
    {
      size += size < sizeof (text) ? got : 0;
    }

  HANDLE either[] = { ready, process };
  DWORD code = EXIT_SUCCESS;
  DPBool success
      = WaitForMultipleObjects (DP_COUNTOF (either), either, FALSE, INFINITE)
        == WAIT_OBJECT_0;
  if (!success
      && (!GetExitCodeProcess (process, &code) || code == EXIT_SUCCESS))
    {
      code = EXIT_FAILURE;
    }

  fwrite (text, 1, size, success ? stdout : stderr);
  exit ((DPInt)code);
}

DPBool
dpcDetach (DPInt argc, DPChar *argv[])
{
  DP_UNUSED (argc);
  DP_UNUSED (argv);

  WCHAR name[64];
  DWORD length
      = GetEnvironmentVariableW (DPC_READY_ENV, name, DP_COUNTOF (name));
  if (length > 0 && length < DP_COUNTOF (name))
    {
      // This is the program in the background.
      SetEnvironmentVariableW (DPC_READY_ENV, NULL);
      dpcReadyEvent = OpenEventW (EVENT_MODIFY_STATE, FALSE, name);

      return dpcReadyEvent != NULL;
    }

  swprintf (name, DP_COUNTOF (name), L"Local\\dpal-ready-%lu",
            GetCurrentProcessId ());
  HANDLE ready = CreateEventW (NULL, TRUE, FALSE, name);
  if (!dpcFlush () || !ready || !SetEnvironmentVariableW (DPC_READY_ENV, name))
    {
      return DP_FALSE;
    }

  // Two handles of one pipe: the program closes both on its own.
  SECURITY_ATTRIBUTES inherit = { sizeof (inherit), NULL, TRUE };
  PROCESS_INFORMATION process = { 0 };
  HANDLE self = GetCurrentProcess ();
  HANDLE input;
  HANDLE outputs[2];
  if (!CreatePipe (&input, &outputs[0], &inherit, 0)
      || !DuplicateHandle (self, outputs[0], self, &outputs[1], 0, TRUE,
                           DUPLICATE_SAME_ACCESS)
      || !dpcRespawn (&process, outputs))
    {
      return DP_FALSE;
    }

  CloseHandle (outputs[0]);
  CloseHandle (outputs[1]);
  dpcDetachAwait (process.hProcess, ready, input);

  return DP_FALSE;
}

DPVoid
dpcDetachReady (DPVoid)
{
  if (!dpcReadyEvent)
    {
      return;
    }

  // Set before the output ends, so that both are there for the other side.
  dpcFlush ();
  SetEvent (dpcReadyEvent);
  CloseHandle (dpcReadyEvent);
  dpcReadyEvent = NULL;

  DPInt null = _open ("NUL", _O_WRONLY | _O_BINARY);
  if (null >= 0)
    {
      _dup2 (null, _fileno (stdout));
      _dup2 (null, _fileno (stderr));
      _close (null);
    }
}
