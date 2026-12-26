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

/*
 * The process list as an INI file:
 *
 *   ; Comment, also with #
 *   [name]
 *   Id=1
 *   App=/usr/bin/web
 *   Dir=/srv/web
 *   Arg=web
 *   Arg=--verbose
 *   Env=(Name=PORT,Value=8080)
 *   MaxMemory=0
 *   LogMaxSize=0
 *   LogRotation=1
 *   RestartSec=0
 *   StopSec=0
 *
 * App, Dir and one Arg are required. Values are taken as they are, blanks
 * included. Unknown keys are ignored.
 */

#ifndef DP_CORE_INI_H
#define DP_CORE_INI_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "core/buffer.h"
#include "core/error.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Receives a process from the file.
 *
 * @param user Pointer given to dpIniParse().
 * @param spec The process; valid during the call only.
 * @return DP_OK to go on, or the status to end with; the function records
 *         the details itself.
 */
typedef DPStatus (*DPIniFn) (DPVoid *user, const DPSpec *spec);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Reads a process list, one process at a time. Processes before an error
 * are delivered.
 *
 * @param text   Contents of the file, which are taken apart in place.
 * @param fn     Receives the processes.
 * @param user   Passed to fn.
 * @param logger Receives warnings.
 * @param error  Receives the details of a failure; line tells where.
 * @return DP_OK, DP_ESYNTAX, DP_EMEM, or what fn returned.
 */
DPStatus dpIniParse (DPBuffer *text, DPIniFn fn, DPVoid *user,
                     const DPLogger *logger, DPError *error);

/**
 * Starts a process list.
 *
 * @param text Buffer to append to.
 */
DPVoid dpIniBegin (DPBuffer *text);

/**
 * Writes a process.
 *
 * @param text  Buffer to append to.
 * @param spec  Process to write.
 * @param error Receives the details of a failure.
 * @return DP_OK, or DP_EARG when a value does not fit on a line.
 */
DPStatus dpIniAdd (DPBuffer *text, const DPSpec *spec, DPError *error);

#endif
