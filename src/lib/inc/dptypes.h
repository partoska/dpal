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

#ifndef DPTYPES_H
#define DPTYPES_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include <stdarg.h>
#include <stddef.h>

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#ifdef __cplusplus
typedef bool DPBool;
#else
typedef _Bool DPBool;
#endif
typedef char DPChar;
typedef signed char DPSChar;
typedef unsigned char DPByte;
typedef short DPShort;
typedef unsigned short DPWord;
typedef int DPInt;
typedef unsigned int DPDword;
typedef long DPLong;
typedef unsigned long DPULong;
typedef unsigned long long DPQword;

typedef void DPVoid;
typedef size_t DPSize;
typedef va_list DPVaList;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_TRUE ((DPBool)1)
#define DP_FALSE ((DPBool)0)

#define DP_UNUSED(x) ((void)(x))
#define DP_COUNTOF(a) (sizeof (a) / sizeof ((a)[0]))
#define DP_XSTR(s) DP_STR (s)
#define DP_STR(s) #s

/* Variable arguments of a function, kept in a DPVaList. */
#define DP_VA_START(args, last) va_start (args, last)
#define DP_VA_ARG(args, type) va_arg (args, type)
#define DP_VA_END(args) va_end (args)

/* Format checking of printf-style functions. MinGW names the archetype of
 * the C library it links (__MINGW_PRINTF_FORMAT, from the system headers
 * included above). */
#if defined(__MINGW_PRINTF_FORMAT)
#define DP_PRINTF(fmt, args)                                                  \
  __attribute__ ((format (__MINGW_PRINTF_FORMAT, fmt, args)))
#elif defined(__GNUC__) || defined(__clang__)
#define DP_PRINTF(fmt, args) __attribute__ ((format (printf, fmt, args)))
#else
#define DP_PRINTF(fmt, args)
#endif

#endif
