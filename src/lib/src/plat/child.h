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

/* Child processes. */

#ifndef DP_PLAT_CHILD_H
#define DP_PLAT_CHILD_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dpal.h"
#include "plat/loop.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Seconds from dpChildStop() to dpChildKill() unless set otherwise; 0 for
 *  never. Windows programs often cannot be asked to end. */
#ifdef _WIN32
#define DP_CHILD_STOP_SEC (10)
#else
#define DP_CHILD_STOP_SEC (0)
#endif

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Opaque child, from dpChildStart(); released by dpChildRelease(). */
typedef struct DPChild DPChild;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Starts a program together with a group for the processes it starts. It
 * inherits no files of this process, its input stays open and silent, and
 * the loop wakes when it ends.
 *
 * @param child Receives the child.
 * @param loop  Loop to read its output in.
 * @param spec  What to run.
 * @param dir   Absolute path of the directory to run in.
 * @param inDir Receives whether the directory is what failed.
 * @return 0, or a system error code when the program could not be started.
 */
DPInt dpChildStart (DPChild **child, DPLoop *loop, const DPSpec *spec,
                    const DPChar *dir, DPBool *inDir);

/**
 * Gets the system identifier of a child.
 *
 * @param child Child to inspect.
 */
DPInt dpChildPid (const DPChild *child);

/**
 * Gets a stream with the output of a child, which stays its owner.
 *
 * @param child  Child to inspect.
 * @param output Which output.
 */
DPStream *dpChildOutput (const DPChild *child, DPOutput output);

/**
 * Tells whether a child has ended, without waiting. Processes it started may
 * go on.
 *
 * @param child Child to check.
 * @param exit  Receives how it ended.
 * @param code  Receives the exit code or the signal.
 * @return DP_TRUE when it has.
 */
DPBool dpChildEnded (DPChild *child, DPExit *exit, DPInt *code);

/**
 * Asks a child and the processes it started to end.
 *
 * @param child Child to stop.
 * @return 0, or a system error code.
 */
DPInt dpChildStop (DPChild *child);

/**
 * Ends a child and the processes it started at once.
 *
 * @param child Child to kill.
 * @return 0, or a system error code.
 */
DPInt dpChildKill (DPChild *child);

/**
 * Closes the streams of a child and forgets it; one still running is left
 * behind. Accepts NULL.
 *
 * @param child Child to release.
 */
DPVoid dpChildRelease (DPChild *child);

#endif
