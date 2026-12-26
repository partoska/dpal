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

/* Bytes that grow as needed. */

#ifndef DP_CORE_BUFFER_H
#define DP_CORE_BUFFER_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dptypes.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Buffer; all zeros is an empty one. When memory runs out, it turns into a
 *  failed one that ignores everything, so checking once at the end is
 *  enough. */
typedef struct DPBuffer
{
  DPChar *data;    /**< The bytes, or NULL while empty. */
  DPSize size;     /**< Number of bytes. */
  DPSize capacity; /**< Bytes allocated. */
  DPBool failed;   /**< Memory ran out. */
} DPBuffer;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Appends bytes.
 *
 * @param buffer Buffer to extend.
 * @param data   Bytes to copy.
 * @param size   Number of bytes.
 */
DPVoid dpBufferAdd (DPBuffer *buffer, const DPVoid *data, DPSize size);

/**
 * Appends strings, without the terminating NUL.
 *
 * @param buffer Buffer to extend.
 * @param ...    Strings; the last argument is NULL.
 */
DPVoid dpBufferAddAll (DPBuffer *buffer, ...);

/**
 * Appends a number in decimal digits.
 *
 * @param buffer Buffer to extend.
 * @param number Number to append.
 */
DPVoid dpBufferAddNum (DPBuffer *buffer, DPQword number);

/**
 * Removes bytes from the start.
 *
 * @param buffer Buffer to shorten.
 * @param size   Number of bytes, not more than it has.
 */
DPVoid dpBufferDrop (DPBuffer *buffer, DPSize size);

/**
 * Releases the memory and empties the buffer.
 *
 * @param buffer Buffer to release.
 */
DPVoid dpBufferFree (DPBuffer *buffer);

#endif
