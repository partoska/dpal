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

#include "plat/link.h"
#include "plat/common.h"
#include "plat/system.h"
#include "plat/win32/win32.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_PIPE_NAME_MAX (64)

/* Largest part sent or received at once. */
#define DP_PART_MAX (16384)

/* Longest wait in milliseconds while other clients are being accepted. */
#define DP_OPEN_MAX (5000)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPLink
{
  HANDLE pipe;
  HANDLE done; /* Signaled when an operation has ended. */
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Sorts a system error code into a status. */
static DPStatus
dpLinkFail (DWORD error, DPInt *code)
{
  *code = (DPInt)error;
  switch (error)
    {
    case ERROR_FILE_NOT_FOUND: // No pipe
    case ERROR_BROKEN_PIPE:
    case ERROR_NO_DATA:
    case ERROR_PIPE_NOT_CONNECTED:
      return DP_EOFFLINE;
    case ERROR_SEM_TIMEOUT:
    case ERROR_PIPE_BUSY:
      return DP_ETIMEOUT;
    default:
      return DP_ESYS;
    }
}

/* Connects to a pipe, waiting for a free instance of it. */
static DWORD
dpLinkConnect (HANDLE *pipe, const WCHAR *name)
{
  DPQword deadline = dpTimeNow () + DP_OPEN_MAX;
  for (;;)
    {
      // The other side learns who this is, but cannot act as this user.
      *pipe = CreateFileW (name, GENERIC_READ | GENERIC_WRITE, 0, NULL,
                           OPEN_EXISTING,
                           FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT
                               | SECURITY_IDENTIFICATION,
                           NULL);
      if (*pipe != INVALID_HANDLE_VALUE)
        {
          return ERROR_SUCCESS;
        }

      DWORD error = GetLastError ();
      if (error != ERROR_PIPE_BUSY || dpTimeNow () >= deadline)
        {
          return error;
        }

      WaitNamedPipeW (name, DP_OPEN_MAX);
    }
}

/* Waits until an operation has ended. */
static DPStatus
dpLinkAwait (DPLink *link, OVERLAPPED *operation, BOOL success,
             DPDword timeout, DWORD *bytes, DPInt *code)
{
  DWORD error = success ? ERROR_SUCCESS : GetLastError ();
  if (error != ERROR_SUCCESS && error != ERROR_IO_PENDING)
    {
      return dpLinkFail (error, code);
    }

  if (WaitForSingleObject (link->done, timeout) != WAIT_OBJECT_0)
    {
      // The memory is in use until the operation is really over, and it may
      // still succeed.
      CancelIoEx (link->pipe, operation);
    }

  if (GetOverlappedResult (link->pipe, operation, bytes, TRUE))
    {
      return DP_OK;
    }

  error = GetLastError ();

  return error == ERROR_OPERATION_ABORTED ? DP_ETIMEOUT
                                          : dpLinkFail (error, code);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPStatus
dpLinkOpen (DPLink **link, const DPChar *dir, DPInt *code)
{
  DPLink *opened = dpMemZalloc (sizeof (*opened));
  if (!opened)
    {
      return dpLinkFail (ERROR_NOT_ENOUGH_MEMORY, code);
    }

  WCHAR name[DP_PIPE_NAME_MAX];
  dpPipeName (dir, name, DP_COUNTOF (name));

  opened->done = CreateEventW (NULL, TRUE, FALSE, NULL);
  DWORD error
      = opened->done ? dpLinkConnect (&opened->pipe, name) : GetLastError ();
  if (error != ERROR_SUCCESS)
    {
      dpLinkClose (opened);

      return dpLinkFail (error, code);
    }

  *link = opened;

  return DP_OK;
}

DPVoid
dpLinkClose (DPLink *link)
{
  if (link)
    {
      dpHandleClose (link->pipe);
      dpHandleClose (link->done);
      dpMemFree (link);
    }
}

DPStatus
dpLinkSend (DPLink *link, const DPVoid *data, DPSize size, DPDword timeout,
            DPInt *code)
{
  const DPChar *left = data;
  while (size > 0)
    {
      OVERLAPPED operation = { 0 };
      operation.hEvent = link->done;
      DWORD part = size > DP_PART_MAX ? DP_PART_MAX : (DWORD)size;
      DWORD sent = 0;
      BOOL success = WriteFile (link->pipe, left, part, NULL, &operation);
      DPStatus status
          = dpLinkAwait (link, &operation, success, timeout, &sent, code);
      if (status != DP_OK)
        {
          return status;
        }

      left += sent;
      size -= sent;
    }

  return DP_OK;
}

DPStatus
dpLinkRecv (DPLink *link, DPVoid *data, DPSize size, DPDword timeout,
            DPInt *code)
{
  DPChar *next = data;
  while (size > 0)
    {
      OVERLAPPED operation = { 0 };
      operation.hEvent = link->done;
      DWORD part = size > DP_PART_MAX ? DP_PART_MAX : (DWORD)size;
      DWORD got = 0;
      BOOL success = ReadFile (link->pipe, next, part, NULL, &operation);
      DPStatus status
          = dpLinkAwait (link, &operation, success, timeout, &got, code);
      if (status != DP_OK)
        {
          return status;
        }

      next += got;
      size -= got;
    }

  return DP_OK;
}
