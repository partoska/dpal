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
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_TAIL_LINE_MAX (4096)
#define DP_TAIL_READ_MAX (4096)

/* Most reads of a log per poll, so that a busy one does not hold up the
 * others. */
#define DP_TAIL_READS (256)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* A followed log. A file is recognized by its identity, not by its name,
 * which changes with every rotation. */
typedef struct DPTailLog
{
  DPTail *tail;
  DPChar name[DP_NAME_MAX];
  DPOutput output;
  DPChar *path;

  DPFile *file; /* The one being read, or NULL. */
  DPFileInfo fileInfo;
  DPQword offset;

  /* The newest rotated file seen. It is kept open, so that no other file
   * can get its identity. */
  DPFile *newest;
  DPFileInfo newestInfo;

  DPChar line[DP_TAIL_LINE_MAX]; /* Start of a line without its end. */
  DPSize length;
  DPBool cut; /* The line has been delivered so far, but continues. */
} DPTailLog;

struct DPTail
{
  DPChar workdir[DP_PATH_MAX];
  DPTailFn handler;
  DPVoid *user;
  DPTailLog **logs;
  DPSize count;
  DPError error;
};

/* Search for the start of the last lines, through several files. */
typedef struct DPTailSearch
{
  DPSize wanted;
  DPSize found;
  DPBool atEnd; /* At the end of the newest file. */
} DPTailSearch;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Lines
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPStatus
dpTailFail (DPTailLog *log, DPInt code)
{
  return dpFailSys (&log->tail->error, DP_ESYS, code, "Cannot read %s",
                    log->path);
}

static DPStatus
dpTailDeliver (DPTailLog *log)
{
  DPTail *tail = log->tail;
  DPSize length = log->length;
  log->length = 0;

  return tail->handler (tail->user, log->name, log->output, log->line, length)
             ? DP_OK
             : dpFail (&tail->error, DP_ESYS, "Lines are not taken anymore");
}

/* Delivers a line before its end. That must not make an empty line. */
static DPStatus
dpTailCut (DPTailLog *log)
{
  log->cut = DP_TRUE;

  return dpTailDeliver (log);
}

static DPStatus
dpTailFeed (DPTailLog *log, const DPChar *data, DPSize size)
{
  DPStatus status = DP_OK;
  for (DPSize i = 0; i < size && status == DP_OK; ++i)
    {
      DPBool cut = log->cut;
      log->cut = DP_FALSE;
      if (data[i] != '\n')
        {
          log->line[log->length++] = data[i];
          status = log->length == sizeof (log->line) ? dpTailCut (log) : DP_OK;
        }
      else if (!cut)
        {
          status = dpTailDeliver (log);
        }
    }

  return status;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Files
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPBool
dpTailSame (const DPFileInfo *a, const DPFileInfo *b)
{
  return a->index != 0 && a->index == b->index && a->device == b->device;
}

static DPFile *
dpTailOpen (const DPChar *path, DPFileInfo *info)
{
  DPFile *file;
  if (dpFileOpen (&file, path, DP_FILE_READ) != 0)
    {
      return NULL;
    }

  if (dpFileInfo (file, info) != 0)
    {
      dpFileClose (file);

      return NULL;
    }

  return file;
}

static DPFile *
dpTailOpenRotated (const DPTailLog *log, DPDword index, DPFileInfo *info)
{
  DPChar path[DP_PATH_MAX];

  return dpLogFileRotated (log->path, index, path, sizeof (path))
             ? dpTailOpen (path, info)
             : NULL;
}

/* Continues with the current log from its start, if there is one. */
static DPVoid
dpTailSwitch (DPTailLog *log)
{
  dpFileClose (log->file);
  log->file = dpTailOpen (log->path, &log->fileInfo);
  log->offset = 0;
}

static DPVoid
dpTailRemember (DPTailLog *log)
{
  static const DPFileInfo NOTHING = { 0, 0, 0 };

  dpFileClose (log->newest);
  log->newest = dpTailOpenRotated (log, 0, &log->newestInfo);
  if (!log->newest)
    {
      log->newestInfo = NOTHING;
    }
}

/* Delivers the rest of a file, or as much as reads allow. */
static DPStatus
dpTailRead (DPTailLog *log, DPFile *file, DPSize reads, DPQword *bytes,
            DPBool *atEnd)
{
  *atEnd = DP_FALSE;
  for (DPSize i = 0; i < reads && !*atEnd; ++i)
    {
      DPChar data[DP_TAIL_READ_MAX];
      DPSize got;
      DPInt code = dpFileRead (file, data, sizeof (data), &got);
      if (code != 0)
        {
          return dpTailFail (log, code);
        }

      *bytes += got;
      *atEnd = got == 0;

      DPStatus status = dpTailFeed (log, data, got);
      if (status != DP_OK)
        {
          return status;
        }
    }

  return DP_OK;
}

static DPStatus
dpTailReadAll (DPTailLog *log, DPFile *file, DPQword *bytes)
{
  DPBool atEnd;

  return dpTailRead (log, file, (DPSize)-1, bytes, &atEnd);
}

/* Reads on in the current file. */
static DPStatus
dpTailReadOn (DPTailLog *log, DPQword *bytes, DPBool *atEnd)
{
  DPQword more = 0;
  DPStatus status = dpTailRead (log, log->file, DP_TAIL_READS, &more, atEnd);
  log->offset += more;
  *bytes += more;

  return status;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Last lines
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Looks for line starts in a block, from its end. Returns DP_TRUE with the
 * position of the first wanted line when it is there. */
static DPBool
dpTailSearchBlock (DPTailSearch *search, const DPChar *data, DPSize size,
                   DPSize *position)
{
  for (DPSize i = size; i > 0; --i)
    {
      // The newline that ends the log starts no line.
      DPBool last = search->atEnd;
      search->atEnd = DP_FALSE;
      if (data[i - 1] == '\n' && !last && ++search->found == search->wanted)
        {
          *position = i;

          return DP_TRUE;
        }
    }

  return DP_FALSE;
}

/* Reads exactly size bytes from a position. */
static DPBool
dpTailReadAt (DPFile *file, DPQword offset, DPChar *data, DPSize size)
{
  if (dpFileSeek (file, offset) != 0)
    {
      return DP_FALSE;
    }

  while (size > 0)
    {
      DPSize got;
      if (dpFileRead (file, data, size, &got) != 0 || got == 0)
        {
          return DP_FALSE;
        }

      data += got;
      size -= got;
    }

  return DP_TRUE;
}

/* Finds where the wanted lines start in a file. Returns DP_FALSE when they
 * start before it. */
static DPBool
dpTailSearchFile (DPTailSearch *search, DPFile *file, DPQword size,
                  DPQword *offset)
{
  DPQword end = size;
  while (end > 0)
    {
      DPChar data[DP_TAIL_READ_MAX];
      DPQword start = end > sizeof (data) ? end - sizeof (data) : 0;
      DPSize length = (DPSize)(end - start);
      if (!dpTailReadAt (file, start, data, length))
        {
          // Rather nothing old than everything.
          *offset = size;

          return DP_TRUE;
        }

      DPSize position;
      if (dpTailSearchBlock (search, data, length, &position))
        {
          *offset = start + position;

          return DP_TRUE;
        }

      end = start;
    }

  *offset = 0;

  return DP_FALSE;
}

/* Delivers the last lines from the rotated files. The current file does not
 * have enough of them and is delivered whole afterwards. */
static DPStatus
dpTailBacklogRotated (DPTailLog *log, DPTailSearch *search)
{
  // All files are opened first, as a rotation may rename them meanwhile.
  DPFile *files[DP_LOG_ROTATION_MAX];
  DPSize count = 0;
  DPQword offset = 0;
  DPBool complete = DP_FALSE;
  while (count < DP_COUNTOF (files) && !complete)
    {
      DPFileInfo info;
      DPFile *file = dpTailOpenRotated (log, (DPDword)count, &info);
      if (!file || dpTailSame (&info, &log->fileInfo))
        {
          // The end, or the current file has just been rotated.
          dpFileClose (file);
          break;
        }

      files[count++] = file;
      complete = dpTailSearchFile (search, file, info.size, &offset);
    }

  DPStatus status = DP_OK;
  for (DPSize i = count; i > 0; --i)
    {
      DPQword bytes = 0;
      DPFile *file = files[i - 1];
      if (status == DP_OK)
        {
          DPInt code = dpFileSeek (file, i == count ? offset : 0);
          status = code == 0 ? dpTailReadAll (log, file, &bytes)
                             : dpTailFail (log, code);
        }

      dpFileClose (file);
    }

  return status;
}

/* Delivers the last lines and leaves the file where to read on. */
static DPStatus
dpTailBacklog (DPTailLog *log, DPSize lines)
{
  DPTailSearch search = { lines, 0, DP_TRUE };
  DPQword offset = log->fileInfo.size;
  DPStatus status = DP_OK;
  if (lines > 0
      && !dpTailSearchFile (&search, log->file, log->fileInfo.size, &offset))
    {
      status = dpTailBacklogRotated (log, &search);
    }

  if (status != DP_OK)
    {
      return status;
    }

  log->offset = offset;
  DPInt code = dpFileSeek (log->file, offset);
  if (code != 0)
    {
      return dpTailFail (log, code);
    }

  // What is written meanwhile is left to the next poll.
  DPBool atEnd = DP_FALSE;
  while (status == DP_OK && !atEnd && log->offset < log->fileInfo.size)
    {
      DPQword bytes = 0;
      status = dpTailReadOn (log, &bytes, &atEnd);
    }

  return status;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Following
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Counts the rotated files that are newer than the one read last: those in
 * front of it. When it is gone, those in front of the one that was the
 * newest are; when that is gone too, all are. */
static DPDword
dpTailCountNewer (const DPTailLog *log)
{
  DPDword count = 0;
  DPDword beforeNewest = DP_LOG_ROTATION_MAX;
  for (; count < DP_LOG_ROTATION_MAX; ++count)
    {
      DPChar path[DP_PATH_MAX];
      DPFileInfo info;
      if (!dpLogFileRotated (log->path, count, path, sizeof (path))
          || dpPathInfo (path, &info) != 0)
        {
          break;
        }

      if (dpTailSame (&info, &log->fileInfo))
        {
          return count;
        }

      if (dpTailSame (&info, &log->newestInfo)
          && beforeNewest == DP_LOG_ROTATION_MAX)
        {
          beforeNewest = count;
        }
    }

  return beforeNewest < count ? beforeNewest : count;
}

/* Delivers the files rotated since the last read, oldest first. */
static DPStatus
dpTailCatchUp (DPTailLog *log, DPQword *bytes)
{
  for (DPDword i = dpTailCountNewer (log); i > 0; --i)
    {
      DPFileInfo info;
      DPFile *file = dpTailOpenRotated (log, i - 1, &info);
      if (!file)
        {
          continue;
        }

      DPStatus status = dpTailReadAll (log, file, bytes);
      dpFileClose (file);
      if (status != DP_OK)
        {
          return status;
        }
    }

  dpTailRemember (log);

  return DP_OK;
}

/* Delivers what is new in the files. */
static DPStatus
dpTailAdvance (DPTailLog *log, DPQword *bytes)
{
  // This comes before reading: when the log turns out to be rotated, the
  // old file is complete, and nothing is lost by leaving it at its end.
  DPFileInfo current;
  DPBool exists = dpPathInfo (log->path, &current) == 0;
  DPBool atEnd = DP_TRUE;
  if (log->file)
    {
      DPFileInfo info;
      if (dpFileInfo (log->file, &info) == 0 && info.size < log->offset)
        {
          // It was emptied.
          dpFileSeek (log->file, 0);
          log->offset = 0;
        }

      DPStatus status = dpTailReadOn (log, bytes, &atEnd);
      if (status != DP_OK)
        {
          return status;
        }
    }

  // A removed log stays open until there is a new one: closed, its identity
  // could go to a newer file. That is also why it is closed after catching
  // up only.
  if (!exists || !atEnd
      || (log->file && dpTailSame (&log->fileInfo, &current)))
    {
      return DP_OK;
    }

  DPStatus status = dpTailCatchUp (log, bytes);
  if (status != DP_OK)
    {
      return status;
    }

  dpTailSwitch (log);

  return log->file ? dpTailReadOn (log, bytes, &atEnd) : DP_OK;
}

static DPStatus
dpTailPollLog (DPTailLog *log)
{
  DPQword bytes = 0;
  DPStatus status = dpTailAdvance (log, &bytes);
  if (status != DP_OK)
    {
      return status;
    }

  // A line without its end may be a prompt, so it does not wait for long.
  return bytes == 0 && log->length > 0 ? dpTailCut (log) : DP_OK;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPTail *
dpTailInit (const DPChar *workdir, DPTailFn handler, DPVoid *user)
{
  DPTail *tail = dpMemZalloc (sizeof (*tail));
  if (!tail)
    {
      return NULL;
    }

  tail->handler = handler;
  tail->user = user;
  if (dpWorkdirFind (workdir, tail->workdir, &tail->error) != DP_OK)
    {
      dpMemFree (tail);

      return NULL;
    }

  return tail;
}

DPVoid
dpTailDestroy (DPTail *tail)
{
  if (!tail)
    {
      return;
    }

  for (DPSize i = 0; i < tail->count; ++i)
    {
      DPTailLog *log = tail->logs[i];
      dpFileClose (log->file);
      dpFileClose (log->newest);
      dpMemFree (log->path);
      dpMemFree (log);
    }

  dpMemFree (tail->logs);
  dpMemFree (tail);
}

const DPError *
dpTailError (const DPTail *tail)
{
  return &tail->error;
}

static DPStatus
dpTailAddLog (DPTail *tail, const DPChar *name, DPOutput output)
{
  DPChar path[DP_PATH_MAX];
  if (dpLogPath (tail->workdir, name, output, path, sizeof (path)) != DP_OK)
    {
      return dpFail (&tail->error, DP_EARG, "Invalid process name \"%s\"",
                     name);
    }

  DPTailLog **logs
      = dpMemRealloc (tail->logs, (tail->count + 1) * sizeof (*logs));
  if (!logs)
    {
      return dpFailMem (&tail->error);
    }

  tail->logs = logs;

  DPTailLog *log = dpMemZalloc (sizeof (*log));
  if (!log)
    {
      return dpFailMem (&tail->error);
    }

  tail->logs[tail->count++] = log;
  log->tail = tail;
  log->output = output;
  dpStrFmt (log->name, sizeof (log->name), "%s", name);
  log->path = dpStrDup (path);

  return log->path ? DP_OK : dpFailMem (&tail->error);
}

DPStatus
dpTailAdd (DPTail *tail, const DPChar *name)
{
  for (DPSize i = 0; i < tail->count; ++i)
    {
      if (dpStrEqual (tail->logs[i]->name, name))
        {
          return DP_OK;
        }
    }

  DPStatus status = dpTailAddLog (tail, name, DP_STDOUT);

  return status == DP_OK ? dpTailAddLog (tail, name, DP_STDERR) : status;
}

DPStatus
dpTailStart (DPTail *tail, DPSize lines)
{
  DPStatus status = DP_OK;
  for (DPSize i = 0; i < tail->count && status == DP_OK; ++i)
    {
      // A missing log is picked up once it appears.
      DPTailLog *log = tail->logs[i];
      dpTailRemember (log);
      dpTailSwitch (log);
      if (log->file)
        {
          status = dpTailBacklog (log, lines);
        }
    }

  return status;
}

DPStatus
dpTailPoll (DPTail *tail)
{
  DPStatus status = DP_OK;
  for (DPSize i = 0; i < tail->count && status == DP_OK; ++i)
    {
      status = dpTailPollLog (tail->logs[i]);
    }

  return status;
}

DPStatus
dpTailFlush (DPTail *tail)
{
  DPStatus status = DP_OK;
  for (DPSize i = 0; i < tail->count && status == DP_OK; ++i)
    {
      if (tail->logs[i]->length > 0)
        {
          status = dpTailCut (tail->logs[i]);
        }
    }

  return status;
}
