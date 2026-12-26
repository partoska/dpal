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

#include "plat/win32/win32.h"

#include <sddl.h>
#include <stdio.h>

#include "plat/common.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_LOCK_NAME "dpal.lock"
#define DP_PIPE_NAME_MAX (64)
#define DP_PIPE_BUFFER (16384)
#define DP_READ_MAX (4096)

/* Most reads of dpStreamDrain(), should a writer never stop. */
#define DP_DRAIN_MAX (1024)

/* Longest wait for canceled operations in milliseconds. */
#define DP_CANCEL_MAX (1000)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

typedef enum DPOpState
{
  DP_OP_IDLE = 0,
  DP_OP_PENDING, /* The system uses its memory. */
  DP_OP_DONE     /* Ended, but not looked at yet. */
} DPOpState;

/* Operation of a stream that goes on in the background. */
typedef struct DPOp
{
  OVERLAPPED overlapped; /* First, so that one gives the other. */
  DPOpState state;
  DWORD bytes;
  DWORD error;
} DPOp;

struct DPStream
{
  DPLoop *loop;
  HANDLE pipe; /* NULL once closed. */
  DPStreamFn fn;
  DPVoid *user;
  DPBool ended;   /* Nothing more arrives. */
  DPBool closing; /* To be closed once the output has left. */

  DPOp read; /* Waits for the client in the stream that listens. */
  DPChar data[DP_READ_MAX];

  DPOp write;
  DPChar *writing; /* Used by the write. */
  DPChar *output;  /* Comes after it. */
  DPSize pending;
};

struct DPLoop
{
  HANDLE port; /* Gets a packet for every operation that ends. */
  HANDLE lock;
  WCHAR pipeName[DP_PIPE_NAME_MAX];
  DPStream *listener;
  DPAcceptFn acceptFn;
  DPVoid *acceptUser;
  DPStream **streams;
  DPSize count;
  DPSize capacity;
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Operations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpOpPrepare (DPOp *op)
{
  ZeroMemory (op, sizeof (*op));
  op->state = DP_OP_PENDING;
}

/* Notes how the call that started an operation went. */
static DPVoid
dpOpStarted (DPOp *op, BOOL success)
{
  // Unless it fails right away, a packet arrives, even when the operation
  // has ended by now.
  DWORD error = success ? ERROR_SUCCESS : GetLastError ();
  if (error != ERROR_SUCCESS && error != ERROR_IO_PENDING)
    {
      op->state = DP_OP_DONE;
      op->error = error;
    }
}

/* Takes packets from the port and marks the operations they are about as
 * done. */
static DPInt
dpLoopCollect (DPLoop *loop, DWORD timeout)
{
  OVERLAPPED_ENTRY entries[32];
  ULONG count = 0;
  do
    {
      if (!GetQueuedCompletionStatusEx (loop->port, entries,
                                        DP_COUNTOF (entries), &count, timeout,
                                        FALSE))
        {
          DWORD error = GetLastError ();

          return error == WAIT_TIMEOUT ? 0 : (DPInt)error;
        }

      for (ULONG i = 0; i < count; ++i)
        {
          DPOp *op = (DPOp *)entries[i].lpOverlapped;
          if (op) // Others are from dpLoopWake().
            {
              op->error = GetOverlappedResult (NULL, &op->overlapped,
                                               &op->bytes, FALSE)
                              ? ERROR_SUCCESS
                              : GetLastError ();
              op->state = DP_OP_DONE;
            }
        }

      timeout = 0;
    }
  while (count == DP_COUNTOF (entries));

  return 0;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Streams
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPStream *
dpStreamAlloc (DPLoop *loop, HANDLE pipe)
{
  DPStream *stream = dpMemZalloc (sizeof (*stream));
  if (!stream || !CreateIoCompletionPort (pipe, loop->port, 0, 0))
    {
      CloseHandle (pipe);
      dpMemFree (stream);

      return NULL;
    }

  stream->loop = loop;
  stream->pipe = pipe;

  return stream;
}

static DPBool
dpStreamAdd (DPLoop *loop, DPStream *stream)
{
  if (loop->count == loop->capacity)
    {
      DPSize capacity = loop->capacity ? loop->capacity * 2 : 8;
      DPStream **streams
          = dpMemRealloc (loop->streams, capacity * sizeof (*streams));
      if (!streams)
        {
          return DP_FALSE;
        }

      loop->streams = streams;
      loop->capacity = capacity;
    }

  loop->streams[loop->count++] = stream;

  return DP_TRUE;
}

DPStream *
dpStreamInit (DPLoop *loop, HANDLE pipe)
{
  DPStream *stream = dpStreamAlloc (loop, pipe);
  if (stream && !dpStreamAdd (loop, stream))
    {
      CloseHandle (pipe);
      dpMemFree (stream);

      return NULL;
    }

  return stream;
}

/* Closes the pipe. The loop releases the stream later, once its owner has
 * closed it and the system does not use its memory anymore. */
static DPVoid
dpStreamEnd (DPStream *stream)
{
  if (stream->pipe)
    {
      CancelIoEx (stream->pipe, NULL);
      CloseHandle (stream->pipe);
      stream->pipe = NULL;
    }

  dpMemFree (stream->output);
  stream->output = NULL;
  stream->pending = 0;
}

static DPBool
dpStreamBusy (const DPStream *stream)
{
  return stream->read.state == DP_OP_PENDING
         || stream->write.state == DP_OP_PENDING;
}

static DPVoid
dpStreamFree (DPStream *stream)
{
  dpMemFree (stream->writing);
  dpMemFree (stream->output);
  dpMemFree (stream);
}

/* Waits for data in the background, when somebody wants it. */
static DPVoid
dpStreamRead (DPStream *stream)
{
  if (stream->pipe && stream->fn && !stream->ended
      && stream->read.state == DP_OP_IDLE)
    {
      dpOpPrepare (&stream->read);
      dpOpStarted (&stream->read,
                   ReadFile (stream->pipe, stream->data, sizeof (stream->data),
                             NULL, &stream->read.overlapped));
    }
}

DPVoid
dpStreamWatch (DPStream *stream, DPStreamFn fn, DPVoid *user)
{
  stream->fn = fn;
  stream->user = user;
  dpStreamRead (stream);
}

/* Delivers what a read got and starts the next one. Returns DP_FALSE when
 * no read has ended. */
static DPBool
dpStreamDeliver (DPStream *stream)
{
  if (stream->read.state != DP_OP_DONE)
    {
      return DP_FALSE;
    }

  // Somebody writing nothing makes a read get nothing, which is not the end.
  DWORD bytes = stream->read.bytes;
  stream->read.state = DP_OP_IDLE;
  stream->ended = stream->read.error != ERROR_SUCCESS;
  if (stream->fn && (stream->ended || bytes > 0))
    {
      stream->fn (stream->user, stream->data, stream->ended ? 0 : bytes);
    }

  dpStreamRead (stream);

  return DP_TRUE;
}

DPVoid
dpStreamDrain (DPStream *stream)
{
  // Operations of other streams that end meanwhile are left for
  // dpLoopWait().
  for (DPInt i = 0; i < DP_DRAIN_MAX; ++i)
    {
      dpLoopCollect (stream->loop, 0);
      if (!dpStreamDeliver (stream))
        {
          return;
        }
    }
}

/* Goes on with the output when the last write has ended. */
static DPVoid
dpStreamFlush (DPStream *stream)
{
  if (stream->write.state == DP_OP_PENDING)
    {
      return;
    }

  if (stream->write.state == DP_OP_DONE
      && stream->write.error != ERROR_SUCCESS)
    {
      // The other side is gone. Reading reports it, unless closed already.
      stream->pending = 0;
    }

  stream->write.state = DP_OP_IDLE;
  dpMemFree (stream->writing);
  stream->writing = NULL;

  if (stream->pending > 0 && stream->pipe)
    {
      DWORD size = (DWORD)stream->pending;
      stream->writing = stream->output;
      stream->output = NULL;
      stream->pending = 0;
      dpOpPrepare (&stream->write);
      dpOpStarted (&stream->write,
                   WriteFile (stream->pipe, stream->writing, size, NULL,
                              &stream->write.overlapped));
    }
  else if (stream->closing)
    {
      dpStreamEnd (stream);
    }
}

DPVoid
dpStreamSend (DPStream *stream, const DPVoid *data, DPSize size)
{
  if (!stream->pipe)
    {
      return;
    }

  DPChar *output = dpMemRealloc (stream->output, stream->pending + size);
  if (!output)
    {
      // Half a message helps nobody.
      dpStreamEnd (stream);

      return;
    }

  dpMemMove (output + stream->pending, data, size);
  stream->output = output;
  stream->pending += size;
  dpStreamFlush (stream);
}

DPVoid
dpStreamClose (DPStream *stream)
{
  if (!stream)
    {
      return;
    }

  // What was written stays readable for the other side.
  stream->fn = NULL;
  stream->closing = DP_TRUE;
  if (stream->pending == 0 && stream->write.state != DP_OP_PENDING)
    {
      dpStreamEnd (stream);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Listening
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Describes access for this user and the system only. Release the result
 * with LocalFree(). */
static PSECURITY_DESCRIPTOR
dpAccessPrivate (DPVoid)
{
  union
  {
    TOKEN_USER user;
    DPByte space[sizeof (TOKEN_USER) + SECURITY_MAX_SID_SIZE];
  } owner;
  HANDLE token = NULL;
  DWORD size = 0;
  LPWSTR sid = NULL;
  PSECURITY_DESCRIPTOR descriptor = NULL;
  if (OpenProcessToken (GetCurrentProcess (), TOKEN_QUERY, &token)
      && GetTokenInformation (token, TokenUser, &owner, sizeof (owner), &size)
      && ConvertSidToStringSidW (owner.user.User.Sid, &sid))
    {
      WCHAR rules[256];
      swprintf (rules, DP_COUNTOF (rules), L"D:P(A;;GA;;;%ls)(A;;GA;;;SY)",
                sid);
      ConvertStringSecurityDescriptorToSecurityDescriptorW (
          rules, SDDL_REVISION_1, &descriptor, NULL);
      LocalFree (sid);
    }

  dpHandleClose (token);

  return descriptor;
}

/* Opens another instance of the pipe and waits for a client in the
 * background. */
static DPInt
dpListenerOpen (DPLoop *loop, DPBool first)
{
  SECURITY_ATTRIBUTES attributes = { sizeof (attributes), NULL, FALSE };
  attributes.lpSecurityDescriptor = dpAccessPrivate ();
  if (!attributes.lpSecurityDescriptor)
    {
      return (DPInt)GetLastError ();
    }

  HANDLE pipe
      = CreateNamedPipeW (loop->pipeName,
                          PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED
                              | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
                          PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT
                              | PIPE_REJECT_REMOTE_CLIENTS,
                          PIPE_UNLIMITED_INSTANCES, DP_PIPE_BUFFER,
                          DP_PIPE_BUFFER, 0, &attributes);
  DPInt code = pipe == INVALID_HANDLE_VALUE ? (DPInt)GetLastError () : 0;
  LocalFree (attributes.lpSecurityDescriptor);
  if (code != 0)
    {
      return code;
    }

  loop->listener = dpStreamAlloc (loop, pipe);
  if (!loop->listener)
    {
      return ERROR_NOT_ENOUGH_MEMORY;
    }

  // A client that was faster shows as an error, which ends the wait too.
  DPOp *connect = &loop->listener->read;
  dpOpPrepare (connect);
  dpOpStarted (connect, ConnectNamedPipe (pipe, &connect->overlapped));

  return 0;
}

/* Hands over the client that has connected, if any. */
static DPVoid
dpLoopAccept (DPLoop *loop)
{
  if (!loop->acceptFn)
    {
      return;
    }

  if (!loop->listener)
    {
      // There was no memory for it the last time.
      dpListenerOpen (loop, DP_FALSE);

      return;
    }

  DPStream *stream = loop->listener;
  if (stream->read.state != DP_OP_DONE)
    {
      return;
    }

  // A client that is gone already is found out by the first read.
  stream->read.state = DP_OP_IDLE;
  loop->listener = NULL;
  dpListenerOpen (loop, DP_FALSE);
  if (!dpStreamAdd (loop, stream))
    {
      dpStreamEnd (stream);
      dpStreamFree (stream);

      return;
    }

  loop->acceptFn (loop->acceptUser, stream);
}

/* Takes the file that marks the directory as served. The system releases it
 * when this process ends, however that happens. */
static DPStatus
dpLoopLock (DPLoop *loop, const DPChar *dir, DPInt *code)
{
  DPChar path[DP_PATH_MAX];
  if (!dpPathJoin (dir, DP_LOCK_NAME, path, sizeof (path)))
    {
      *code = ERROR_FILENAME_EXCED_RANGE;

      return DP_ESYS;
    }

  WCHAR *wide = dpWidePath (path, code);
  if (!wide)
    {
      return DP_ESYS;
    }

  // Nobody else can open it meanwhile.
  loop->lock = CreateFileW (wide, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
  *code = loop->lock == INVALID_HANDLE_VALUE ? (DPInt)GetLastError () : 0;
  dpMemFree (wide);
  if (*code != 0)
    {
      loop->lock = NULL;
    }

  if (*code == ERROR_SHARING_VIOLATION)
    {
      return DP_ETAKEN;
    }

  return *code == 0 ? DP_OK : DP_ESYS;
}

DPStatus
dpLoopListen (DPLoop *loop, const DPChar *dir, DPAcceptFn fn, DPVoid *user,
              DPInt *code)
{
  DPStatus status = dpLoopLock (loop, dir, code);
  if (status != DP_OK)
    {
      return status;
    }

  dpPipeName (dir, loop->pipeName, DP_COUNTOF (loop->pipeName));
  *code = dpListenerOpen (loop, DP_TRUE);
  if (*code != 0)
    {
      dpHandleClose (loop->lock);
      loop->lock = NULL;

      return DP_ESYS;
    }

  loop->acceptFn = fn;
  loop->acceptUser = user;

  return DP_OK;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Loop
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPLoop *
dpLoopInit (DPVoid)
{
  DPLoop *loop = dpMemZalloc (sizeof (*loop));
  if (!loop)
    {
      return NULL;
    }

  loop->port = CreateIoCompletionPort (INVALID_HANDLE_VALUE, NULL, 0, 1);
  if (!loop->port)
    {
      dpMemFree (loop);

      return NULL;
    }

  return loop;
}

/* Releases the streams closed since the last time. */
static DPVoid
dpLoopSweep (DPLoop *loop)
{
  DPSize kept = 0;
  for (DPSize i = 0; i < loop->count; ++i)
    {
      DPStream *stream = loop->streams[i];
      if (stream->closing && !stream->pipe && !dpStreamBusy (stream))
        {
          dpStreamFree (stream);
        }
      else
        {
          loop->streams[kept++] = stream;
        }
    }

  loop->count = kept;
}

DPVoid
dpLoopDestroy (DPLoop *loop)
{
  if (!loop)
    {
      return;
    }

  if (loop->listener && !dpStreamAdd (loop, loop->listener))
    {
      dpStreamEnd (loop->listener);
    }

  for (DPSize i = 0; i < loop->count; ++i)
    {
      loop->streams[i]->fn = NULL;
      loop->streams[i]->closing = DP_TRUE;
      dpStreamEnd (loop->streams[i]);
    }

  // The memory of an operation is free only after its packet has come.
  DPQword deadline = dpTimeNow () + DP_CANCEL_MAX;
  dpLoopSweep (loop);
  while (loop->count > 0 && dpTimeNow () < deadline)
    {
      dpLoopCollect (loop, 50);
      dpLoopSweep (loop);
    }

  dpHandleClose (loop->lock);
  CloseHandle (loop->port);
  dpMemFree (loop->streams);
  dpMemFree (loop);
}

DPVoid
dpLoopWake (DPLoop *loop)
{
  PostQueuedCompletionStatus (loop->port, 0, 0, NULL);
}

/* Tells whether an operation has ended without having been looked at. */
static DPBool
dpLoopReady (const DPLoop *loop)
{
  if (loop->listener && loop->listener->read.state == DP_OP_DONE)
    {
      return DP_TRUE;
    }

  for (DPSize i = 0; i < loop->count; ++i)
    {
      if (loop->streams[i]->read.state == DP_OP_DONE
          || loop->streams[i]->write.state == DP_OP_DONE)
        {
          return DP_TRUE;
        }
    }

  return DP_FALSE;
}

DPInt
dpLoopWait (DPLoop *loop, DPInt timeout)
{
  dpLoopSweep (loop);

  DWORD longest = timeout < 0 ? INFINITE : (DWORD)timeout;
  DPInt code = dpLoopCollect (loop, dpLoopReady (loop) ? 0 : longest);
  if (code != 0)
    {
      return code;
    }

  // The functions called may add streams, which moves the array, and close
  // others, which stay in their place until the next sweep.
  DPSize count = loop->count;
  for (DPSize i = 0; i < count; ++i)
    {
      DPStream *stream = loop->streams[i];
      if (stream->write.state == DP_OP_DONE)
        {
          dpStreamFlush (stream);
        }

      dpStreamDeliver (stream);
    }

  dpLoopAccept (loop);

  return 0;
}
