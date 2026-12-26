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

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "plat/common.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Memory
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid *
dpMemZalloc (DPSize size)
{
  return calloc (1, size ? size : 1);
}

DPVoid *
dpMemRealloc (DPVoid *ptr, DPSize size)
{
  return realloc (ptr, size ? size : 1);
}

DPVoid
dpMemFree (DPVoid *ptr)
{
  free (ptr);
}

DPVoid
dpMemMove (DPVoid *dst, const DPVoid *src, DPSize size)
{
  if (size > 0)
    {
      memmove (dst, src, size);
    }
}

DPVoid *
dpMemFind (const DPVoid *ptr, DPChar c, DPSize size)
{
  return size > 0 ? memchr (ptr, c, size) : NULL;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Strings
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPSize
dpStrLen (const DPChar *str)
{
  return strlen (str);
}

DPBool
dpStrEqual (const DPChar *a, const DPChar *b)
{
  return strcmp (a, b) == 0;
}

DPBool
dpStrStarts (const DPChar *str, const DPChar *prefix)
{
  return strncmp (str, prefix, strlen (prefix)) == 0;
}

DPChar *
dpStrFind (const DPChar *str, DPChar c)
{
  return strchr (str, c);
}

DPChar *
dpStrFindAny (const DPChar *str, const DPChar *set)
{
  return strpbrk (str, set);
}

DPChar *
dpStrDup (const DPChar *str)
{
  DPSize size = strlen (str) + 1;
  DPChar *copy = malloc (size);
  if (copy)
    {
      memcpy (copy, str, size);
    }

  return copy;
}

DPQword
dpStrToNum (const DPChar *str, const DPChar **end)
{
  DPChar *stop = NULL;
  DPQword number = strtoull (str, &stop, 10);
  if (end)
    {
      *end = stop;
    }

  return number;
}

DPBool
dpStrFmt (DPChar *dst, DPSize size, const DPChar *fmt, ...)
{
  DPVaList args;
  DP_VA_START (args, fmt);
  DPBool complete = dpStrFmtV (dst, size, fmt, args);
  DP_VA_END (args);

  return complete;
}

DPBool
dpStrFmtV (DPChar *dst, DPSize size, const DPChar *fmt, DPVaList args)
{
  DPInt length = vsnprintf (dst, size, fmt, args);

  return length >= 0 && (DPSize)length < size;
}
