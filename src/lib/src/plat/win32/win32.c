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
#include <string.h>

#include "plat/common.h"
#include "plat/system.h"
#include "plat/win32/win32.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Longest path most functions take without a prefix. Directories have to
 * leave room for a short file name. */
#define DP_SHORT_PATH_MAX (MAX_PATH - 12)

#define DP_LONG_PREFIX L"\\\\?\\"
#define DP_LONG_SHARE_PREFIX L"\\\\?\\UNC\\"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Text
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

WCHAR *
dpWide (const DPChar *text, DPInt *code)
{
  DPInt length
      = MultiByteToWideChar (CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0);
  if (length <= 0)
    {
      *code = (DPInt)GetLastError ();

      return NULL;
    }

  WCHAR *wide = dpMemZalloc ((DPSize)length * sizeof (*wide));
  if (!wide)
    {
      *code = ERROR_NOT_ENOUGH_MEMORY;

      return NULL;
    }

  MultiByteToWideChar (CP_UTF8, 0, text, -1, wide, length);

  return wide;
}

DPBool
dpNarrow (const WCHAR *text, DPChar *out, DPSize size)
{
  return WideCharToMultiByte (CP_UTF8, 0, text, -1, out, (DPInt)size, NULL,
                              NULL)
         > 0;
}

WCHAR *
dpWidePath (const DPChar *path, DPInt *code)
{
  WCHAR *wide = dpWide (path, code);
  if (!wide)
    {
      return NULL;
    }

  // Only a full path may have the prefix that lifts the limit.
  DWORD capacity = GetFullPathNameW (wide, 0, NULL, NULL);
  DPSize room = DP_COUNTOF (DP_LONG_SHARE_PREFIX);
  WCHAR *full = dpMemZalloc ((capacity + room) * sizeof (*full));
  if (capacity == 0 || !full)
    {
      *code = capacity == 0 ? (DPInt)GetLastError () : ERROR_NOT_ENOUGH_MEMORY;
      dpMemFree (wide);
      dpMemFree (full);

      return NULL;
    }

  DWORD length = GetFullPathNameW (wide, capacity, full, NULL);
  dpMemFree (wide);
  if (length < DP_SHORT_PATH_MAX || wcsncmp (full, L"\\\\?\\", 4) == 0
      || wcsncmp (full, L"\\\\.\\", 4) == 0)
    {
      return full;
    }

  // "\\server\share" becomes "\\?\UNC\server\share".
  DPBool share = full[0] == L'\\' && full[1] == L'\\';
  const WCHAR *prefix = share ? DP_LONG_SHARE_PREFIX : DP_LONG_PREFIX;
  DPSize skip = share ? 2 : 0;
  DPSize size = wcslen (prefix);
  memmove (full + size, full + skip, (length - skip + 1) * sizeof (*full));
  memcpy (full, prefix, size * sizeof (*full));

  return full;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Handles
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpHandleClose (HANDLE handle)
{
  if (handle && handle != INVALID_HANDLE_VALUE)
    {
      CloseHandle (handle);
    }
}

DPVoid
dpPipeName (const DPChar *dir, WCHAR *out, DPSize size)
{
  // Names of pipes are short and have no directories, so the path is hashed
  // (FNV-1a). Resolving it first gives all spellings the same name.
  DPChar path[DP_PATH_MAX];
  dpPathResolve (dir, path);

  DPQword hash = 14695981039346656037ULL;
  for (const DPChar *c = path; *c != '\0'; ++c)
    {
      hash = (hash ^ (DPByte)*c) * 1099511628211ULL;
    }

  swprintf (out, size, L"\\\\.\\pipe\\dpal-%08lx%08lx", (DPULong)(hash >> 32),
            (DPULong)(hash & 0xffffffffUL));
}
