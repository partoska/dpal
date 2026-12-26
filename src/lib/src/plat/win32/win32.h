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

/* What the Windows sources of the platform layer share. */

#ifndef DP_PLAT_WIN32_H
#define DP_PLAT_WIN32_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <windows.h>

#include "plat/loop.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Text
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Converts UTF-8 to a new UTF-16 string; release it with dpMemFree().
 *
 * @param text NUL-terminated UTF-8 string.
 * @param code Receives the system error code on failure.
 * @return New string, or NULL.
 */
WCHAR *dpWide (const DPChar *text, DPInt *code);

/**
 * Converts UTF-16 to UTF-8.
 *
 * @param text NUL-terminated UTF-16 string.
 * @param out  Receives the UTF-8 string.
 * @param size Capacity of out in bytes.
 * @return DP_FALSE when it does not fit.
 */
DPBool dpNarrow (const WCHAR *text, DPChar *out, DPSize size);

/**
 * Converts a path for the system, which then takes a long one as well.
 *
 * @param path Path in UTF-8.
 * @param code Receives the system error code on failure.
 * @return New string to release with dpMemFree(), or NULL.
 */
WCHAR *dpWidePath (const DPChar *path, DPInt *code);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Handles
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Closes a handle. Accepts NULL and INVALID_HANDLE_VALUE.
 *
 * @param handle Handle to close.
 */
DPVoid dpHandleClose (HANDLE handle);

/**
 * Names the pipe that belongs to a directory.
 *
 * @param dir  Absolute path of the directory.
 * @param out  Receives the name.
 * @param size Capacity of out in characters.
 */
DPVoid dpPipeName (const DPChar *dir, WCHAR *out, DPSize size);

/**
 * Takes over a pipe opened for overlapped operations.
 *
 * @param loop Loop to read and write it in.
 * @param pipe Pipe; closed on failure as well.
 * @return New stream, or NULL when out of memory.
 */
DPStream *dpStreamInit (DPLoop *loop, HANDLE pipe);

#endif
