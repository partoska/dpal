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
#include <poll.h>
#include <unistd.h>

#include "plat/common.h"
#include "plat/link.h"
#include "plat/posix/posix.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPLink
{
  DPInt fd;
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Sorts an error number into a status. */
static DPStatus
dpLinkFail (DPInt error, DPInt *code)
{
  *code = error;
  switch (error)
    {
    case ENOENT:       // No socket
    case ECONNREFUSED: // A socket left behind by a crash
    case ECONNRESET:
    case EPIPE:
      return DP_EOFFLINE;
    default:
      return DP_ESYS;
    }
}

static DPStatus
dpLinkAwait (DPLink *link, DPShort events, DPDword timeout, DPInt *code)
{
  struct pollfd item = { link->fd, events, 0 };
  DPInt ready;
  do
    {
      ready = poll (&item, 1, (DPInt)timeout);
    }
  while (ready < 0 && errno == EINTR);

  if (ready < 0)
    {
      return dpLinkFail (errno, code);
    }

  return ready == 0 ? DP_ETIMEOUT : DP_OK;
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
      return dpLinkFail (ENOMEM, code);
    }

  DPInt error = dpSocketOpen (&opened->fd, dir, DP_FALSE);
  if (error != 0)
    {
      dpMemFree (opened);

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
      close (link->fd);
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
      DPSize sent = 0;
      DPInt error = dpSocketSend (link->fd, left, size, &sent);
      if (error == EAGAIN || error == EWOULDBLOCK)
        {
          DPStatus status = dpLinkAwait (link, POLLOUT, timeout, code);
          if (status != DP_OK)
            {
              return status;
            }
        }
      else if (error != 0)
        {
          return dpLinkFail (error, code);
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
      DPStatus status = dpLinkAwait (link, POLLIN, timeout, code);
      if (status != DP_OK)
        {
          return status;
        }

      ssize_t got = read (link->fd, next, size);
      if (got < 0 && errno != EINTR)
        {
          return dpLinkFail (errno, code);
        }

      if (got == 0)
        {
          return DP_EOFFLINE;
        }

      if (got > 0)
        {
          next += got;
          size -= (DPSize)got;
        }
    }

  return DP_OK;
}
