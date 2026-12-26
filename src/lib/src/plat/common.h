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

/* Memory and strings; the same on every system. */

#ifndef DP_PLAT_COMMON_H
#define DP_PLAT_COMMON_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dptypes.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Memory
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Allocates zeroed memory; release it with dpMemFree().
 *
 * @param size Number of bytes; 0 still gives a valid, unique block.
 * @return New block, or NULL when out of memory.
 */
DPVoid *dpMemZalloc (DPSize size);

/**
 * Resizes a block, keeping its contents up to the smaller size; bytes
 * beyond the old size are uninitialized.
 *
 * @param ptr  Block to resize, or NULL for a new one.
 * @param size New size in bytes; 0 still gives a valid, unique block.
 * @return Resized block, possibly moved, or NULL when out of memory; ptr
 *         then stays valid and unchanged.
 */
DPVoid *dpMemRealloc (DPVoid *ptr, DPSize size);

/**
 * Releases a block. Accepts NULL.
 *
 * @param ptr Block to release.
 */
DPVoid dpMemFree (DPVoid *ptr);

/**
 * Copies bytes between blocks, which may overlap.
 *
 * @param dst  Destination, at least size bytes.
 * @param src  Source, at least size bytes.
 * @param size Number of bytes.
 */
DPVoid dpMemMove (DPVoid *dst, const DPVoid *src, DPSize size);

/**
 * Finds the first occurrence of a byte.
 *
 * @param ptr  Block to search.
 * @param c    Byte to find.
 * @param size Number of bytes to search.
 * @return Pointer to the byte, or NULL when there is none.
 */
DPVoid *dpMemFind (const DPVoid *ptr, DPChar c, DPSize size);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Strings
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Measures a string.
 *
 * @param str NUL-terminated string.
 * @return Number of bytes before the terminating NUL.
 */
DPSize dpStrLen (const DPChar *str);

/**
 * Tells whether two strings are the same.
 *
 * @param a NUL-terminated string.
 * @param b NUL-terminated string.
 * @return DP_TRUE when equal, byte by byte.
 */
DPBool dpStrEqual (const DPChar *a, const DPChar *b);

/**
 * Tells whether a string starts with another one.
 *
 * @param str    NUL-terminated string.
 * @param prefix NUL-terminated start to look for.
 * @return DP_TRUE when it does.
 */
DPBool dpStrStarts (const DPChar *str, const DPChar *prefix);

/**
 * Finds the first occurrence of a character.
 *
 * @param str NUL-terminated string to search.
 * @param c   Character to find; '\0' finds the terminator.
 * @return Pointer into str at the first c, or NULL when there is none.
 */
DPChar *dpStrFind (const DPChar *str, DPChar c);

/**
 * Finds the first occurrence of any character from a set.
 *
 * @param str NUL-terminated string to search.
 * @param set NUL-terminated characters to find.
 * @return Pointer into str at the first match, or NULL when there is none.
 */
DPChar *dpStrFindAny (const DPChar *str, const DPChar *set);

/**
 * Copies a string into a new one; release it with dpMemFree().
 *
 * @param str NUL-terminated string.
 * @return New string, or NULL when out of memory.
 */
DPChar *dpStrDup (const DPChar *str);

/**
 * Reads the decimal number a string starts with, as strtoull() does.
 *
 * @param str NUL-terminated string.
 * @param end Receives the first character after the number, unless NULL.
 * @return The number, 0 when there is none, or the largest DPQword when it
 *         does not fit.
 */
DPQword dpStrToNum (const DPChar *str, const DPChar **end);

/**
 * Formats into a buffer like snprintf(), truncating to fit.
 *
 * @param dst  Buffer; always NUL-terminated when size is not 0.
 * @param size Capacity of dst in bytes.
 * @param fmt  printf()-style format.
 * @param ...  Arguments of fmt.
 * @return DP_FALSE when the result was truncated.
 */
DPBool dpStrFmt (DPChar *dst, DPSize size, const DPChar *fmt, ...)
    DP_PRINTF (3, 4);

/**
 * Formats into a buffer like vsnprintf(), as dpStrFmt() does.
 *
 * @param dst  Buffer; always NUL-terminated when size is not 0.
 * @param size Capacity of dst in bytes.
 * @param fmt  printf()-style format.
 * @param args Arguments of fmt.
 * @return DP_FALSE when the result was truncated.
 */
DPBool dpStrFmtV (DPChar *dst, DPSize size, const DPChar *fmt, DPVaList args);

#endif
