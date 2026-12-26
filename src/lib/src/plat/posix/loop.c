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
#include <poll.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "plat/common.h"
#include "plat/posix/posix.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_LOCK_NAME "dpal.lock"
#define DP_LOOPS_MAX (16)
#define DP_READ_MAX (16384)

/* Most reads of dpStreamDrain(), should a writer never stop. */
#define DP_DRAIN_MAX (256)

/* Entries of the poll set in front of those of the streams. */
#define DP_POLL_WAKE (0)
#define DP_POLL_LISTEN (1)
#define DP_POLL_STREAMS (2)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPStream
{
  DPInt fd; /* -1 once closed. */
  DPStreamFn fn;
  DPVoid *user;
  DPBool ended;   /* Nothing more arrives. */
  DPBool closing; /* To be closed once the output has left. */
  DPChar *output;
  DPSize pending;
};

struct DPLoop
{
  DPInt wake[2];
  DPInt lock;
  DPInt listener;
  DPChar *dir;
  DPAcceptFn acceptFn;
  DPVoid *acceptUser;
  DPStream **streams;
  DPSize count;
  DPSize capacity;
  struct pollfd *polls;
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Variables
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* A signal has no address, so its handler wakes every loop. Free slots hold
 * 0, others the descriptor to write to. */
static volatile sig_atomic_t dpWakeFds[DP_LOOPS_MAX];
static struct sigaction dpChildPrevious;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Child signal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Makes a descriptor readable on its other end. When its pipe is full, it is
 * readable already. */
static DPVoid
dpWakeWrite (DPInt fd)
{
  DPInt saved = errno;
  ssize_t written = write (fd, "", 1);
  DP_UNUSED (written);
  errno = saved;
}

static DPVoid
dpChildSignal (DPInt sig, siginfo_t *info, DPVoid *context)
{
  for (DPSize i = 0; i < DP_LOOPS_MAX; ++i)
    {
      if (dpWakeFds[i] != 0)
        {
          dpWakeWrite (dpWakeFds[i]);
        }
    }

  if (dpChildPrevious.sa_flags & SA_SIGINFO)
    {
      dpChildPrevious.sa_sigaction (sig, info, context);
    }
  else if (dpChildPrevious.sa_handler != SIG_DFL
           && dpChildPrevious.sa_handler != SIG_IGN)
    {
      dpChildPrevious.sa_handler (sig);
    }
}

static DPBool
dpWakeUsed (DPVoid)
{
  for (DPSize i = 0; i < DP_LOOPS_MAX; ++i)
    {
      if (dpWakeFds[i] != 0)
        {
          return DP_TRUE;
        }
    }

  return DP_FALSE;
}

/* Has SIGCHLD wake a descriptor. The first one installs the handler. */
static DPBool
dpWakeAdd (DPInt fd)
{
  DPBool first = !dpWakeUsed ();
  DPSize slot = 0;
  while (slot < DP_LOOPS_MAX && dpWakeFds[slot] != 0)
    {
      ++slot;
    }

  if (slot == DP_LOOPS_MAX)
    {
      return DP_FALSE;
    }

  if (first)
    {
      sigaction (SIGCHLD, NULL, &dpChildPrevious);

      struct sigaction action = { 0 };
      action.sa_sigaction = dpChildSignal;
      action.sa_flags = SA_SIGINFO | SA_RESTART | SA_NOCLDSTOP;
      sigemptyset (&action.sa_mask);
      sigaction (SIGCHLD, &action, NULL);
    }

  dpWakeFds[slot] = fd;

  return DP_TRUE;
}

static DPVoid
dpWakeRemove (DPInt fd)
{
  DPBool found = DP_FALSE;
  for (DPSize i = 0; i < DP_LOOPS_MAX; ++i)
    {
      if (dpWakeFds[i] == fd)
        {
          dpWakeFds[i] = 0;
          found = DP_TRUE;
        }
    }

  if (found && !dpWakeUsed ())
    {
      sigaction (SIGCHLD, &dpChildPrevious, NULL);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Streams
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPStream *
dpStreamInit (DPLoop *loop, DPInt fd)
{
  if (loop->count == loop->capacity)
    {
      DPSize capacity = loop->capacity ? loop->capacity * 2 : 8;
      DPStream **streams
          = dpMemRealloc (loop->streams, capacity * sizeof (*streams));
      if (streams)
        {
          loop->streams = streams;
        }

      struct pollfd *polls = dpMemRealloc (
          loop->polls, (DP_POLL_STREAMS + capacity) * sizeof (*polls));
      if (polls)
        {
          loop->polls = polls;
        }

      if (!streams || !polls)
        {
          close (fd);

          return NULL;
        }

      loop->capacity = capacity;
    }

  DPStream *stream = dpMemZalloc (sizeof (*stream));
  if (!stream)
    {
      close (fd);

      return NULL;
    }

  stream->fd = fd;
  loop->streams[loop->count++] = stream;

  return stream;
}

DPVoid
dpStreamWatch (DPStream *stream, DPStreamFn fn, DPVoid *user)
{
  stream->fn = fn;
  stream->user = user;
}

/* Delivers what one read gets. Returns DP_FALSE when there is nothing. */
static DPBool
dpStreamRead (DPStream *stream)
{
  if (!stream->fn || stream->ended || stream->fd < 0)
    {
      return DP_FALSE;
    }

  DPChar data[DP_READ_MAX];
  ssize_t got = read (stream->fd, data, sizeof (data));
  if (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
    {
      return DP_FALSE;
    }

  stream->ended = got <= 0;
  stream->fn (stream->user, data, got > 0 ? (DPSize)got : 0);

  return got > 0;
}

DPVoid
dpStreamDrain (DPStream *stream)
{
  for (DPInt i = 0; i < DP_DRAIN_MAX; ++i)
    {
      if (!dpStreamRead (stream))
        {
          return;
        }
    }
}

/* Closes the descriptor. The loop releases the stream later, once its owner
 * has closed it. */
static DPVoid
dpStreamEnd (DPStream *stream)
{
  dpFdClose (stream->fd);
  stream->fd = -1;
  dpMemFree (stream->output);
  stream->output = NULL;
  stream->pending = 0;
}

static DPVoid
dpStreamFlush (DPStream *stream)
{
  DPSize sent = 0;
  DPInt code
      = dpSocketSend (stream->fd, stream->output, stream->pending, &sent);
  if (code != 0 && code != EAGAIN && code != EWOULDBLOCK)
    {
      // The other side is gone. Reading reports it, unless closed already.
      sent = stream->pending;
    }

  stream->pending -= sent;
  dpMemMove (stream->output, stream->output + sent, stream->pending);

  if (stream->pending == 0 && stream->closing)
    {
      dpStreamEnd (stream);
    }
}

DPVoid
dpStreamSend (DPStream *stream, const DPVoid *data, DPSize size)
{
  if (stream->fd < 0)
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

  stream->fn = NULL;
  stream->closing = DP_TRUE;
  if (stream->pending == 0)
    {
      dpStreamEnd (stream);
    }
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

  loop->wake[0] = -1;
  loop->wake[1] = -1;
  loop->lock = -1;
  loop->listener = -1;
  loop->polls = dpMemZalloc (DP_POLL_STREAMS * sizeof (*loop->polls));
  if (!loop->polls || dpFdPipe (loop->wake) != 0
      || dpFdSetup (loop->wake[0], DP_FALSE) != 0
      || dpFdSetup (loop->wake[1], DP_FALSE) != 0
      || !dpWakeAdd (loop->wake[1]))
    {
      dpLoopDestroy (loop);

      return NULL;
    }

  return loop;
}

DPVoid
dpLoopDestroy (DPLoop *loop)
{
  if (!loop)
    {
      return;
    }

  dpWakeRemove (loop->wake[1]);

  // The socket goes before the lock: once that is free, another loop may
  // have a socket of its own there.
  if (loop->listener >= 0)
    {
      dpSocketRemove (loop->dir);
    }

  dpFdClose (loop->listener);
  dpFdClose (loop->lock);

  for (DPSize i = 0; i < loop->count; ++i)
    {
      dpStreamEnd (loop->streams[i]);
      dpMemFree (loop->streams[i]);
    }

  dpFdClose (loop->wake[0]);
  dpFdClose (loop->wake[1]);
  dpMemFree (loop->streams);
  dpMemFree (loop->polls);
  dpMemFree (loop->dir);
  dpMemFree (loop);
}

DPVoid
dpLoopWake (DPLoop *loop)
{
  dpWakeWrite (loop->wake[1]);
}

/* Fills the poll set and returns its size. */
static DPSize
dpLoopCollect (DPLoop *loop)
{
  loop->polls[DP_POLL_WAKE].fd = loop->wake[0];
  loop->polls[DP_POLL_WAKE].events = POLLIN;
  loop->polls[DP_POLL_LISTEN].fd = loop->listener;
  loop->polls[DP_POLL_LISTEN].events = POLLIN;

  for (DPSize i = 0; i < loop->count; ++i)
    {
      const DPStream *stream = loop->streams[i];
      struct pollfd *item = &loop->polls[DP_POLL_STREAMS + i];
      DPBool reads = stream->fn && !stream->ended;
      DPBool writes = stream->pending > 0;

      // A negative descriptor is skipped; one without events would still
      // report the end of the other side again and again.
      item->fd = reads || writes ? stream->fd : -1;
      item->events = (DPShort)((reads ? POLLIN : 0) | (writes ? POLLOUT : 0));
    }

  return DP_POLL_STREAMS + loop->count;
}

static DPVoid
dpLoopAccept (DPLoop *loop)
{
  DPInt fd = accept (loop->listener, NULL, NULL);
  if (fd < 0)
    {
      return;
    }

  if (dpFdSetup (fd, DP_FALSE) != 0)
    {
      close (fd);

      return;
    }

#ifdef SO_NOSIGPIPE
  DPInt on = 1;
  setsockopt (fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof (on));
#endif

  DPStream *stream = dpStreamInit (loop, fd);
  if (stream)
    {
      loop->acceptFn (loop->acceptUser, stream);
    }
}

/* Releases the streams closed since the last time. */
static DPVoid
dpLoopSweep (DPLoop *loop)
{
  DPSize kept = 0;
  for (DPSize i = 0; i < loop->count; ++i)
    {
      if (loop->streams[i]->fd < 0 && loop->streams[i]->closing)
        {
          dpMemFree (loop->streams[i]);
        }
      else
        {
          loop->streams[kept++] = loop->streams[i];
        }
    }

  loop->count = kept;
}

DPInt
dpLoopWait (DPLoop *loop, DPInt timeout)
{
  dpLoopSweep (loop);

  DPSize count = loop->count;
  if (poll (loop->polls, (nfds_t)dpLoopCollect (loop), timeout) < 0)
    {
      return errno == EINTR ? 0 : errno;
    }

  if (loop->polls[DP_POLL_WAKE].revents)
    {
      DPChar data[64];
      while (read (loop->wake[0], data, sizeof (data)) == sizeof (data))
        {
        }
    }

  // The functions called may add streams, which moves the arrays, and close
  // others, which stay in their place until the next sweep.
  for (DPSize i = 0; i < count; ++i)
    {
      DPStream *stream = loop->streams[i];
      DPInt events = loop->polls[DP_POLL_STREAMS + i].revents;
      if ((events & POLLOUT) && stream->fd >= 0 && stream->pending > 0)
        {
          dpStreamFlush (stream);
        }

      if (events & ~POLLOUT)
        {
          dpStreamRead (stream);
          if (stream->closing && stream->fd >= 0
              && (events & (POLLHUP | POLLERR)))
            {
              // Nobody is left to take the rest.
              dpStreamEnd (stream);
            }
        }
    }

  if (loop->polls[DP_POLL_LISTEN].revents & POLLIN)
    {
      dpLoopAccept (loop);
    }

  return 0;
}

/* Takes the lock that marks the directory as served. The system releases it
 * when this process ends, however that happens. */
static DPStatus
dpLoopLock (DPLoop *loop, DPInt *code)
{
  DPChar path[DP_PATH_MAX];
  if (!dpPathJoin (loop->dir, DP_LOCK_NAME, path, sizeof (path)))
    {
      *code = ENAMETOOLONG;

      return DP_ESYS;
    }

  loop->lock = open (path, O_RDWR | O_CREAT | O_CLOEXEC, S_IRUSR | S_IWUSR);
  if (loop->lock < 0)
    {
      *code = errno;

      return DP_ESYS;
    }

  if (flock (loop->lock, LOCK_EX | LOCK_NB) != 0)
    {
      *code = errno;

      return *code == EWOULDBLOCK ? DP_ETAKEN : DP_ESYS;
    }

  return DP_OK;
}

DPStatus
dpLoopListen (DPLoop *loop, const DPChar *dir, DPAcceptFn fn, DPVoid *user,
              DPInt *code)
{
  loop->dir = dpStrDup (dir);
  if (!loop->dir)
    {
      *code = ENOMEM;

      return DP_ESYS;
    }

  DPStatus status = dpLoopLock (loop, code);
  if (status == DP_OK)
    {
      // A crash leaves the socket behind; with the lock it is ours.
      dpSocketRemove (dir);
      *code = dpSocketOpen (&loop->listener, dir, DP_TRUE);
      if (*code == 0)
        {
          *code = dpFdSetup (loop->listener, DP_FALSE);
        }

      status = *code == 0 ? DP_OK : DP_ESYS;
    }

  if (status != DP_OK)
    {
      dpFdClose (loop->listener);
      dpFdClose (loop->lock);
      dpMemFree (loop->dir);
      loop->listener = -1;
      loop->lock = -1;
      loop->dir = NULL;

      return status;
    }

  loop->acceptFn = fn;
  loop->acceptUser = user;

  return DP_OK;
}
