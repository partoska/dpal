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

/* What the command line tool needs from the system. */

#ifndef DPC_PLAT_H
#define DPC_PLAT_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dptypes.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Strings and memory
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Measures a string.
 *
 * @param str NUL-terminated string.
 * @return Number of bytes before the terminating NUL.
 */
DPSize dpcStrLen (const DPChar *str);

/**
 * Tells whether two strings are the same.
 *
 * @param a NUL-terminated string.
 * @param b NUL-terminated string.
 */
DPBool dpcStrEqual (const DPChar *a, const DPChar *b);

/**
 * Tells whether two strings start with the same bytes.
 *
 * @param a      NUL-terminated string.
 * @param b      NUL-terminated string.
 * @param length Number of bytes to compare.
 */
DPBool dpcStrEqualN (const DPChar *a, const DPChar *b, DPSize length);

/**
 * Finds the first occurrence of a character.
 *
 * @param str NUL-terminated string to search.
 * @param c   Character to find.
 * @return Pointer into str, or NULL when there is none.
 */
const DPChar *dpcStrFind (const DPChar *str, DPChar c);

/**
 * Finds the last component of a path.
 *
 * @param path Path to search.
 * @return Pointer into path after the last separator.
 */
const DPChar *dpcPathBase (const DPChar *path);

/**
 * Reads a string of decimal digits.
 *
 * @param str    NUL-terminated string.
 * @param max    Largest number accepted.
 * @param number Receives the number.
 * @return DP_FALSE when it is something else.
 */
DPBool dpcStrToNum (const DPChar *str, DPDword max, DPDword *number);

/**
 * Allocates zeroed memory; release it with dpcMemFree().
 *
 * @param count Number of items.
 * @param size  Size of an item in bytes.
 * @return New block, or NULL when out of memory.
 */
DPVoid *dpcMemZalloc (DPSize count, DPSize size);

/**
 * Releases memory. Accepts NULL.
 *
 * @param ptr Block to release.
 */
DPVoid dpcMemFree (DPVoid *ptr);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Output
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Prepares standard output and error for UTF-8 text.
 */
DPVoid dpcOutputInit (DPVoid);

/**
 * Gets the arguments of the program in UTF-8.
 *
 * @param argc Number of arguments; updated.
 * @param argv Arguments given to main().
 * @return Array to use instead of argv.
 */
DPChar **dpcArguments (DPInt *argc, DPChar *argv[]);

/**
 * Prints to standard output.
 *
 * @param fmt printf()-style format.
 * @param ... Arguments of fmt.
 */
DPVoid dpcPrint (const DPChar *fmt, ...) DP_PRINTF (1, 2);

/**
 * Prints to standard error, after what went to standard output.
 *
 * @param fmt printf()-style format.
 * @param ... Arguments of fmt.
 */
DPVoid dpcPrintErr (const DPChar *fmt, ...) DP_PRINTF (1, 2);

/**
 * Writes bytes to standard output.
 *
 * @param data Bytes to write.
 * @param size Number of bytes.
 */
DPVoid dpcWrite (const DPChar *data, DPSize size);

/**
 * Hands over what was printed.
 *
 * @return DP_FALSE when standard output does not take it.
 */
DPBool dpcFlush (DPVoid);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Process
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Suspends the program.
 *
 * @param msec Milliseconds to wait.
 */
DPVoid dpcSleep (DPDword msec);

/**
 * Gets the current directory.
 *
 * @param out  Receives the path.
 * @param size Capacity of out in bytes.
 * @return DP_FALSE when it is unknown or does not fit.
 */
DPBool dpcCurrentDir (DPChar *out, DPSize size);

/**
 * Sets what to do when the user or the system asks the program to end.
 * Also keeps it running when nobody reads its output anymore.
 *
 * @param handler Function to call, in a signal handler or another thread.
 */
DPVoid dpcOnInterrupt (DPVoid (*handler) (DPVoid));

/**
 * Continues in the background. The program in the foreground waits for
 * dpcDetachReady() or the end of the one in the background, and exits with
 * its result; it does not return.
 *
 * @param argc Arguments of the program.
 * @param argv Arguments of the program.
 * @return DP_FALSE when it is impossible.
 */
DPBool dpcDetach (DPInt argc, DPChar *argv[]);

/**
 * Lets the program in the foreground go. Output is dropped from now on.
 * Does nothing without dpcDetach().
 */
DPVoid dpcDetachReady (DPVoid);

#endif
