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
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "plat/common.h"
#include "plat/posix/posix.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPFile
{
  DPInt fd;
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - System
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpSysErrorText (DPInt code, DPChar *out, DPSize size)
{
  dpStrFmt (out, size, "%s", strerror (code));
}

DPInt
dpSysOutOfMemory (DPVoid)
{
  return ENOMEM;
}

DPInt
dpSysPathTooLong (DPVoid)
{
  return ENAMETOOLONG;
}

DPQword
dpTimeNow (DPVoid)
{
  struct timespec now;
  clock_gettime (CLOCK_MONOTONIC, &now);

  return (DPQword)now.tv_sec * 1000 + (DPQword)now.tv_nsec / 1000000;
}

DPVoid
dpTimeSleep (DPDword msec)
{
  struct timespec left;
  left.tv_sec = msec / 1000;
  left.tv_nsec = (DPLong)(msec % 1000) * 1000000;
  nanosleep (&left, NULL);
}

DPBool
dpEnvGet (const DPChar *name, DPChar *out, DPSize size)
{
  const DPChar *value = getenv (name);

  return value && value[0] != '\0' && dpStrFmt (out, size, "%s", value);
}

DPBool
dpEnvHome (DPChar *out, DPSize size)
{
  return dpEnvGet ("HOME", out, size);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Files
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPInt
dpFileOpen (DPFile **file, const DPChar *path, DPFileMode mode)
{
  static const DPInt flags[] = {
    [DP_FILE_READ] = O_RDONLY,
    [DP_FILE_WRITE] = O_WRONLY | O_CREAT | O_TRUNC,
    [DP_FILE_APPEND] = O_WRONLY | O_CREAT | O_APPEND,
  };

  DPInt fd = open (path, flags[mode] | O_CLOEXEC, S_IRUSR | S_IWUSR);
  if (fd < 0)
    {
      return errno;
    }

  DPFile *opened = dpMemZalloc (sizeof (*opened));
  if (!opened)
    {
      close (fd);

      return ENOMEM;
    }

  opened->fd = fd;
  *file = opened;

  return 0;
}

DPInt
dpFileClose (DPFile *file)
{
  if (!file)
    {
      return 0;
    }

  DPInt code = close (file->fd) == 0 ? 0 : errno;
  dpMemFree (file);

  return code;
}

DPInt
dpFileRead (DPFile *file, DPVoid *data, DPSize size, DPSize *got)
{
  ssize_t result;
  do
    {
      result = read (file->fd, data, size);
    }
  while (result < 0 && errno == EINTR);

  *got = result > 0 ? (DPSize)result : 0;

  return result < 0 ? errno : 0;
}

DPInt
dpFileWrite (DPFile *file, const DPVoid *data, DPSize size)
{
  const DPChar *left = data;
  while (size > 0)
    {
      ssize_t written = write (file->fd, left, size);
      if (written < 0 && errno == EINTR)
        {
          continue;
        }

      if (written < 0)
        {
          return errno;
        }

      left += written;
      size -= (DPSize)written;
    }

  return 0;
}

DPInt
dpFileSeek (DPFile *file, DPQword offset)
{
  return lseek (file->fd, (off_t)offset, SEEK_SET) >= 0 ? 0 : errno;
}

DPInt
dpFileSync (DPFile *file)
{
  return fsync (file->fd) == 0 ? 0 : errno;
}

static DPVoid
dpInfoFromStat (DPFileInfo *info, const struct stat *st)
{
  info->device = (DPQword)st->st_dev;
  info->index = (DPQword)st->st_ino;
  info->size = (DPQword)st->st_size;
}

DPInt
dpFileInfo (DPFile *file, DPFileInfo *info)
{
  struct stat st;
  if (fstat (file->fd, &st) != 0)
    {
      return errno;
    }

  dpInfoFromStat (info, &st);

  return 0;
}

DPInt
dpPathInfo (const DPChar *path, DPFileInfo *info)
{
  struct stat st;
  if (stat (path, &st) != 0)
    {
      return errno;
    }

  dpInfoFromStat (info, &st);

  return 0;
}

DPInt
dpPathRemove (const DPChar *path)
{
  return unlink (path) == 0 ? 0 : errno;
}

DPInt
dpPathRename (const DPChar *from, const DPChar *to)
{
  return rename (from, to) == 0 ? 0 : errno;
}

DPBool
dpPathMissing (DPInt code)
{
  return code == ENOENT;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Directories and paths
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPInt
dpDirCreate (const DPChar *path)
{
  if (mkdir (path, S_IRWXU) == 0)
    {
      return 0;
    }

  return errno == EEXIST ? dpDirCheck (path) : errno;
}

DPInt
dpDirCheck (const DPChar *path)
{
  struct stat st;
  if (stat (path, &st) != 0)
    {
      return errno;
    }

  return S_ISDIR (st.st_mode) ? 0 : ENOTDIR;
}

const DPChar *
dpPathBase (const DPChar *path)
{
  const DPChar *slash = strrchr (path, '/');

  return slash ? slash + 1 : path;
}

DPVoid
dpPathResolve (const DPChar *path, DPChar *out)
{
  DPChar *real = realpath (path, NULL);
  dpStrFmt (out, DP_PATH_MAX, "%s", real ? real : path);
  free (real);
}

DPBool
dpPathJoin (const DPChar *dir, const DPChar *path, DPChar *out, DPSize size)
{
  if (path[0] == '/')
    {
      return dpStrFmt (out, size, "%s", path);
    }

  DPChar current[DP_PATH_MAX];
  if (!dir)
    {
      if (!getcwd (current, sizeof (current)))
        {
          return DP_FALSE;
        }

      dir = current;
    }

  DPSize length = strlen (dir);
  const DPChar *slash = length > 0 && dir[length - 1] == '/' ? "" : "/";

  return dpStrFmt (out, size, "%s%s%s", dir, slash, path);
}
