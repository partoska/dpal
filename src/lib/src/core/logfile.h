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

/* Log of one output of a process, rotated by size. */

#ifndef DP_CORE_LOGFILE_H
#define DP_CORE_LOGFILE_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dpal.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Log file; all zeros is a closed one. */
typedef struct DPLogFile
{
  DPFile *file;     /**< The open file, or NULL. */
  DPChar *path;     /**< Where it is. */
  DPQword limit;    /**< Size to rotate at, or 0. */
  DPQword left;     /**< Bytes left until then. */
  DPDword rotation; /**< Rotated files to keep. */
} DPLogFile;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 *
 * Functions returning a DPInt return 0, or a system error code.
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Builds the path of a rotated log.
 *
 * @param path  Path of the log.
 * @param index Number of the rotated log, 0 for the newest.
 * @param out   Receives the path.
 * @param size  Capacity of out in bytes.
 * @return DP_FALSE when it does not fit.
 */
DPBool dpLogFileRotated (const DPChar *path, DPDword index, DPChar *out,
                         DPSize size);

/**
 * Opens a log at its end, creating its directory. Rotated files above the
 * number to keep are removed.
 *
 * @param log      Closed log.
 * @param workdir  Working directory.
 * @param name     Name of the process.
 * @param output   Output to be stored.
 * @param limit    Size to rotate at, or 0 for never.
 * @param rotation Rotated files to keep.
 */
DPInt dpLogFileOpen (DPLogFile *log, const DPChar *workdir, const DPChar *name,
                     DPOutput output, DPQword limit, DPDword rotation);

/**
 * Changes when a log rotates. One that is too large already does so with the
 * next write.
 *
 * @param log      Log to change; nothing happens when it is closed.
 * @param limit    Size to rotate at, or 0 for never.
 * @param rotation Rotated files to keep; surplus ones are removed when the log
 *                 is opened the next time.
 */
DPVoid dpLogFileSetLimit (DPLogFile *log, DPQword limit, DPDword rotation);

/**
 * Appends to a log, rotating it whenever it is full.
 *
 * @param log  Log to extend.
 * @param data Bytes to write.
 * @param size Number of bytes.
 */
DPInt dpLogFileWrite (DPLogFile *log, const DPChar *data, DPSize size);

/**
 * Closes a log.
 *
 * @param log Log to close.
 */
DPVoid dpLogFileClose (DPLogFile *log);

#endif
