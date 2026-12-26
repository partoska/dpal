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

/* Command line arguments. */

#ifndef DPC_ARG_H
#define DPC_ARG_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "out.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** What to do. */
typedef enum DPCCommand
{
  DPC_NONE = 0,
  DPC_HELP,
  DPC_VERSION,
  DPC_CONTROL,
  DPC_LIST,
  DPC_START,
  DPC_STOP,
  DPC_RESTART,
  DPC_CREATE,
  DPC_DELETE,
  DPC_IMPORT,
  DPC_RELOAD,
  DPC_EXPORT,
  DPC_PERSIST,
  DPC_KILL,
  DPC_LOG
} DPCCommand;

/** Parsed arguments. */
typedef struct DPCArgs
{
  DPCCommand command; /**< What to do. */
  const DPChar *dir;  /**< Working directory, or NULL. */
  const DPChar *path; /**< File to read or write, or NULL. */
  DPChar **operands;  /**< Processes, or what to create. */
  DPInt operandCount; /**< Number of operands. */
  DPBool all;         /**< All processes; auto-start for control and
                           reload. */
  DPBool detach;      /**< Run the control process in the background. */
  DPBool dryRun;      /**< Only show what a reload would do. */
  DPBool wait;        /**< Wait until it is done. */
  DPBool noFollow;    /**< Print the last lines of logs only. */
  DPBool linesSet;    /**< The number of lines was given. */
  DPBool formatSet;   /**< The format was given. */
  DPBool timeoutSet;  /**< The timeout was given. */
  DPDword lines;      /**< Last lines of logs to print. */
  DPDword timeout;    /**< Longest wait in seconds. */
  DPCFormat format;   /**< Output format. */
} DPCArgs;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Parses and checks the arguments. Options may follow operands, long ones
 * may be shortened, and everything after --create belongs to the new
 * process.
 *
 * @param args Receives the arguments; the operands point into argv, whose
 *             items are reordered.
 * @param argc Number of arguments.
 * @param argv Arguments of the program.
 * @return NULL on success, or what is wrong.
 */
const DPChar *dpcArgParse (DPCArgs *args, DPInt argc, DPChar *argv[]);

#endif
