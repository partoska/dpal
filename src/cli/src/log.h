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

/* Printing logs of several processes. */

#ifndef DPC_LOG_H
#define DPC_LOG_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "out.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Opaque printer of logs, from dpcLogInit(); released by
 *  dpcLogDestroy(). */
typedef struct DPCLog DPCLog;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Allocates a printer without processes.
 *
 * @param workdir Absolute path of the working directory.
 * @return New printer, or NULL when out of memory.
 */
DPCLog *dpcLogInit (const DPChar *workdir);

/**
 * Releases a printer.
 *
 * @param log Printer to destroy.
 */
DPVoid dpcLogDestroy (DPCLog *log);

/**
 * Adds a process.
 *
 * @param log  Printer to modify.
 * @param name Name of the process.
 */
DPVoid dpcLogAdd (DPCLog *log, const DPChar *name);

/**
 * Prints the logs.
 *
 * @param log    Printer to run.
 * @param lines  Number of last lines to start with.
 * @param follow DP_TRUE to go on with new lines until interrupted.
 * @return Exit code of the program.
 */
DPCExit dpcLogRun (DPCLog *log, DPDword lines, DPBool follow);

#endif
