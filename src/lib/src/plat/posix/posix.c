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
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "plat/common.h"
#include "plat/posix/posix.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_SOCKET_NAME "dpal.sock"
#define DP_SOCKET_BACKLOG (16)

/* A socket gone on the other side is an error to handle, not a signal. macOS
 * has an option of the socket for it instead of a flag. */
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL (0)
#endif

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Descriptors
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Moves a descriptor above those of standard input and outputs. */
static DPInt
dpFdRaise (DPInt *fd)
{
  if (*fd > STDERR_FILENO)
    {
      return 0;
    }

  DPInt raised = fcntl (*fd, F_DUPFD, STDERR_FILENO + 1);
  if (raised < 0)
    {
      return errno;
    }

  close (*fd);
  *fd = raised;

  return 0;
}

DPInt
dpFdPipe (DPInt fds[2])
{
  if (pipe (fds) != 0)
    {
      return errno;
    }

  DPInt code = 0;
  for (DPInt i = 0; i < 2 && code == 0; ++i)
    {
      code = dpFdRaise (&fds[i]);
      if (code == 0)
        {
          code = dpFdSetup (fds[i], DP_TRUE);
        }
    }

  if (code != 0)
    {
      close (fds[0]);
      close (fds[1]);
    }

  return code;
}

DPVoid
dpFdClose (DPInt fd)
{
  if (fd >= 0)
    {
      close (fd);
    }
}

DPInt
dpFdSetup (DPInt fd, DPBool block)
{
  if (fcntl (fd, F_SETFD, FD_CLOEXEC) != 0)
    {
      return errno;
    }

  DPInt flags = fcntl (fd, F_GETFL);
  if (flags < 0)
    {
      return errno;
    }

  flags = block ? flags & ~O_NONBLOCK : flags | O_NONBLOCK;

  return fcntl (fd, F_SETFL, flags) == 0 ? 0 : errno;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Sockets
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Binds or connects a socket to an address. */
static DPInt
dpSocketAttach (DPInt fd, const struct sockaddr_un *address, DPBool listener)
{
  const struct sockaddr *generic = (const struct sockaddr *)address;
  if (!listener)
    {
      return connect (fd, generic, sizeof (*address)) == 0 ? 0 : errno;
    }

  // Nobody can connect before listen(), so the mode is set in time.
  if (bind (fd, generic, sizeof (*address)) != 0
      || chmod (address->sun_path, S_IRUSR | S_IWUSR) != 0
      || listen (fd, DP_SOCKET_BACKLOG) != 0)
    {
      return errno;
    }

  return 0;
}

/* Attaches a socket in a directory whose path is too long for an address:
 * it takes a detour through a short-lived symbolic link. */
static DPInt
dpSocketAttachFar (DPInt fd, const DPChar *dir, DPBool listener)
{
  DPChar temp[] = "/tmp/dpal-XXXXXX";
  if (!mkdtemp (temp))
    {
      return errno;
    }

  struct sockaddr_un address = { 0 };
  address.sun_family = AF_UNIX;
  dpStrFmt (address.sun_path, sizeof (address.sun_path),
            "%s/dir/" DP_SOCKET_NAME, temp);

  DPChar link[sizeof (temp) + sizeof ("/dir")];
  dpStrFmt (link, sizeof (link), "%s/dir", temp);

  DPInt code = symlink (dir, link) == 0
                   ? dpSocketAttach (fd, &address, listener)
                   : errno;
  unlink (link);
  rmdir (temp);

  return code;
}

DPInt
dpSocketOpen (DPInt *fd, const DPChar *dir, DPBool listener)
{
  DPInt sock = socket (AF_UNIX, SOCK_STREAM, 0);
  if (sock < 0)
    {
      return errno;
    }

  DPInt code = dpFdRaise (&sock);
  if (code == 0)
    {
      code = dpFdSetup (sock, DP_TRUE);
    }

#ifdef SO_NOSIGPIPE
  DPInt on = 1;
  setsockopt (sock, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof (on));
#endif

  if (code == 0)
    {
      struct sockaddr_un address = { 0 };
      address.sun_family = AF_UNIX;
      code = dpPathJoin (dir, DP_SOCKET_NAME, address.sun_path,
                         sizeof (address.sun_path))
                 ? dpSocketAttach (sock, &address, listener)
                 : dpSocketAttachFar (sock, dir, listener);
    }

  if (code != 0)
    {
      close (sock);

      return code;
    }

  *fd = sock;

  return 0;
}

DPVoid
dpSocketRemove (const DPChar *dir)
{
  DPChar path[DP_PATH_MAX];
  if (dpPathJoin (dir, DP_SOCKET_NAME, path, sizeof (path)))
    {
      unlink (path);
    }
}

DPInt
dpSocketSend (DPInt fd, const DPVoid *data, DPSize size, DPSize *sent)
{
  ssize_t result;
  do
    {
      result = send (fd, data, size, MSG_NOSIGNAL | MSG_DONTWAIT);
    }
  while (result < 0 && errno == EINTR);

  *sent = result > 0 ? (DPSize)result : 0;

  return result < 0 ? errno : 0;
}
