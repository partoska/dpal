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

/* Messages, and lists of processes in several formats. */

#ifndef DPC_OUT_H
#define DPC_OUT_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dpal.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Exit codes; documented in the help and the README. */
typedef enum DPCExit
{
  DPC_EXIT_OK = 0,      /**< Success. */
  DPC_EXIT_FAILURE = 1, /**< Any other failure. */
  DPC_EXIT_USAGE = 2,   /**< Invalid arguments. */
  DPC_EXIT_OFFLINE = 3, /**< No control process is running. */
  DPC_EXIT_MISSING = 4, /**< No such process. */
  DPC_EXIT_TIMEOUT = 5  /**< --wait took too long. */
} DPCExit;

/** Formats of --format. */
typedef enum DPCFormat
{
  DPC_FORMAT_PLAIN = 0, /**< For people. */
  DPC_FORMAT_JSON,      /**< Array of objects, one per line. */
  DPC_FORMAT_CSV,       /**< Table with a header. */
  DPC_FORMAT_ONE        /**< Names only. */
} DPCFormat;

/** List of processes being printed. */
typedef struct DPCList
{
  DPCFormat format;      /**< Format to print. */
  const DPChar *workdir; /**< Where the logs are. */
  DPBool changes;        /**< Every process comes with what happens to it. */
  DPSize count;          /**< Processes printed so far. */
} DPCList;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Finds a format by its name.
 *
 * @param name   Name: plain, json, csv or one.
 * @param format Receives the format.
 * @return DP_FALSE when there is none.
 */
DPBool dpcFormatFind (const DPChar *name, DPCFormat *format);

/**
 * Prints a failure to standard error, as an object with JSON.
 *
 * @param format Format in use.
 * @param error  What failed.
 * @return Exit code for it.
 */
DPCExit dpcReport (DPCFormat format, const DPError *error);

/**
 * Prints to standard error why a process has not started, as dpcReport().
 *
 * @param format Format in use.
 * @param info   Process whose program could not be run.
 */
DPVoid dpcReportStart (DPCFormat format, const DPInfo *info);

/**
 * Prints what comes before the first process.
 *
 * @param list List to begin.
 */
DPVoid dpcListBegin (DPCList *list);

/**
 * Prints a process.
 *
 * @param list List it belongs to.
 * @param info The process.
 */
DPVoid dpcListAdd (DPCList *list, const DPInfo *info);

/**
 * Prints what a reload does to a process. The list has to be one of changes.
 *
 * @param list   List it belongs to.
 * @param change The change.
 * @param dryRun It has not been made.
 */
DPVoid dpcListAddChange (DPCList *list, const DPChange *change, DPBool dryRun);

/**
 * Prints what comes after the last process.
 *
 * @param list List to end.
 */
DPVoid dpcListEnd (DPCList *list);

#endif
