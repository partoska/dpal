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

#include "core/logfile.h"
#include "core/spec.h"
#include "core/workdir.h"
#include "plat/common.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Removes the rotated files from an index on. */
static DPVoid
dpLogFileClean (const DPLogFile *log, DPDword from)
{
  for (DPDword i = from; i < DP_LOG_ROTATION_MAX; ++i)
    {
      DPChar path[DP_PATH_MAX];
      if (dpLogFileRotated (log->path, i, path, sizeof (path)))
        {
          dpPathRemove (path);
        }
    }
}

/* Moves the log to .0, what was there to .1 and so on; the last one is
 * replaced. Without rotated files the log is just removed. */
static DPVoid
dpLogFileShift (const DPLogFile *log)
{
  if (log->rotation == 0)
    {
      dpPathRemove (log->path);

      return;
    }

  DPChar to[DP_PATH_MAX];
  DPChar from[DP_PATH_MAX];
  dpLogFileRotated (log->path, log->rotation - 1, to, sizeof (to));
  for (DPDword i = log->rotation - 1; i > 0; --i)
    {
      dpLogFileRotated (log->path, i - 1, from, sizeof (from));
      dpPathRename (from, to);
      dpMemMove (to, from, sizeof (to));
    }

  dpPathRename (log->path, to);
}

/* Finds out how much fits in. */
static DPInt
dpLogFileMeasure (DPLogFile *log)
{
  DPFileInfo info;
  DPInt code = dpFileInfo (log->file, &info);
  if (code == 0)
    {
      log->left = info.size < log->limit ? log->limit - info.size : 0;
    }

  return code;
}

/* Opens the file at the path. */
static DPInt
dpLogFileReopen (DPLogFile *log)
{
  DPInt code = dpFileOpen (&log->file, log->path, DP_FILE_APPEND);
  if (code != 0)
    {
      return code;
    }

  code = dpLogFileMeasure (log);
  if (code != 0)
    {
      dpFileClose (log->file);
      log->file = NULL;
    }

  return code;
}

static DPInt
dpLogFileRotate (DPLogFile *log)
{
  dpFileClose (log->file);
  log->file = NULL;
  dpLogFileShift (log);

  DPInt code = dpLogFileReopen (log);
  if (code == 0)
    {
      // Should the old file still be there, the log grows for a while
      // rather than losing data.
      log->left = log->limit;
    }

  return code;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPBool
dpLogFileRotated (const DPChar *path, DPDword index, DPChar *out, DPSize size)
{
  return dpStrFmt (out, size, "%s.%u", path, index);
}

DPInt
dpLogFileOpen (DPLogFile *log, const DPChar *workdir, const DPChar *name,
               DPOutput output, DPQword limit, DPDword rotation)
{
  DPChar path[DP_PATH_MAX];
  DPInt code = dpLogDirCreate (workdir);
  if (code != 0)
    {
      return code;
    }

  dpLogPath (workdir, name, output, path, sizeof (path));
  log->path = dpStrDup (path);
  if (!log->path)
    {
      return dpSysOutOfMemory ();
    }

  log->limit = limit;
  log->rotation = rotation;
  code = dpLogFileReopen (log);
  if (code != 0)
    {
      return code;
    }

  if (limit > 0 && log->left == 0)
    {
      code = dpLogFileRotate (log);
    }

  dpLogFileClean (log, limit > 0 ? rotation : 0);

  return code;
}

DPVoid
dpLogFileSetLimit (DPLogFile *log, DPQword limit, DPDword rotation)
{
  log->limit = limit;
  log->rotation = rotation;
  if (log->file && dpLogFileMeasure (log) != 0)
    {
      // Better a log that is too long than one that rotates all the time.
      log->left = limit;
    }
}

DPInt
dpLogFileWrite (DPLogFile *log, const DPChar *data, DPSize size)
{
  // Closed by an earlier failure; that may be over.
  DPInt code = !log->file && log->path ? dpLogFileReopen (log) : 0;

  while (code == 0 && log->file && log->limit > 0 && log->left <= size)
    {
      DPSize part = (DPSize)log->left;
      code = dpFileWrite (log->file, data, part);
      data += part;
      size -= part;
      if (code == 0)
        {
          code = dpLogFileRotate (log);
        }
    }

  if (code == 0 && log->file)
    {
      code = dpFileWrite (log->file, data, size);
      log->left -= log->limit > 0 ? size : 0;
    }

  return code;
}

DPVoid
dpLogFileClose (DPLogFile *log)
{
  dpFileClose (log->file);
  dpMemFree (log->path);
  log->file = NULL;
  log->path = NULL;
}
