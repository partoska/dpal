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

#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Strings and memory
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPSize
dpcStrLen (const DPChar *str)
{
  return strlen (str);
}

DPBool
dpcStrEqual (const DPChar *a, const DPChar *b)
{
  return strcmp (a, b) == 0;
}

DPBool
dpcStrEqualN (const DPChar *a, const DPChar *b, DPSize length)
{
  return strncmp (a, b, length) == 0;
}

const DPChar *
dpcStrFind (const DPChar *str, DPChar c)
{
  return strchr (str, c);
}

const DPChar *
dpcPathBase (const DPChar *path)
{
  const DPChar *base = path;
  for (; *path != '\0'; ++path)
    {
#ifdef _WIN32
      if (*path == '/' || *path == '\\' || *path == ':')
#else
      if (*path == '/')
#endif
        {
          base = path + 1;
        }
    }

  return base;
}

DPBool
dpcStrToNum (const DPChar *str, DPDword max, DPDword *number)
{
  DPQword value = 0;
  const DPChar *c = str;
  for (; *c >= '0' && *c <= '9' && value <= max; ++c)
    {
      value = value * 10 + (DPQword)(*c - '0');
    }

  *number = (DPDword)value;

  return c != str && *c == '\0' && value <= max;
}

DPVoid *
dpcMemZalloc (DPSize count, DPSize size)
{
  return calloc (count ? count : 1, size);
}

DPVoid
dpcMemFree (DPVoid *ptr)
{
  free (ptr);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Output
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpcPrint (const DPChar *fmt, ...)
{
  DPVaList args;
  DP_VA_START (args, fmt);
  vprintf (fmt, args);
  DP_VA_END (args);
}

DPVoid
dpcPrintErr (const DPChar *fmt, ...)
{
  fflush (stdout);

  DPVaList args;
  DP_VA_START (args, fmt);
  vfprintf (stderr, fmt, args);
  DP_VA_END (args);
}

DPVoid
dpcWrite (const DPChar *data, DPSize size)
{
  fwrite (data, 1, size, stdout);
}

DPBool
dpcFlush (DPVoid)
{
  return fflush (stdout) == 0 && !ferror (stdout);
}
