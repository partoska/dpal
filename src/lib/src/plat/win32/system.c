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

#include <string.h>

#include "plat/common.h"
#include "plat/system.h"
#include "plat/win32/win32.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Others may do what they want with an open file, as elsewhere. */
#define DP_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPFile
{
  HANDLE handle;
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - System
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpSysErrorText (DPInt code, DPChar *out, DPSize size)
{
  WCHAR text[512];
  DWORD length = FormatMessageW (
      FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
      (DWORD)code, 0, text, DP_COUNTOF (text), NULL);

  // The texts are sentences with a line break.
  while (length > 0 && wcschr (L"\r\n .", text[length - 1]))
    {
      --length;
    }

  text[length] = L'\0';
  if (length == 0 || !dpNarrow (text, out, size))
    {
      dpStrFmt (out, size, "System error %d", code);
    }
}

DPInt
dpSysOutOfMemory (DPVoid)
{
  return ERROR_NOT_ENOUGH_MEMORY;
}

DPInt
dpSysPathTooLong (DPVoid)
{
  return ERROR_FILENAME_EXCED_RANGE;
}

DPQword
dpTimeNow (DPVoid)
{
  return GetTickCount64 ();
}

DPVoid
dpTimeSleep (DPDword msec)
{
  Sleep (msec);
}

DPBool
dpEnvGet (const DPChar *name, DPChar *out, DPSize size)
{
  DPInt code;
  WCHAR value[DP_PATH_MAX];
  WCHAR *wide = dpWide (name, &code);
  if (!wide)
    {
      return DP_FALSE;
    }

  DWORD length = GetEnvironmentVariableW (wide, value, DP_COUNTOF (value));
  dpMemFree (wide);

  return length > 0 && length < DP_COUNTOF (value)
         && dpNarrow (value, out, size);
}

DPBool
dpEnvHome (DPChar *out, DPSize size)
{
  return dpEnvGet ("USERPROFILE", out, size);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Files
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Opens a path; returns 0 or a system error code. */
static DPInt
dpHandleOpen (HANDLE *handle, const DPChar *path, DWORD access,
              DWORD disposition, DWORD flags)
{
  DPInt code = 0;
  WCHAR *wide = dpWidePath (path, &code);
  if (!wide)
    {
      return code;
    }

  *handle = CreateFileW (wide, access, DP_SHARE_ALL, NULL, disposition, flags,
                         NULL);
  code = *handle == INVALID_HANDLE_VALUE ? (DPInt)GetLastError () : 0;
  dpMemFree (wide);

  return code;
}

DPInt
dpFileOpen (DPFile **file, const DPChar *path, DPFileMode mode)
{
  // Appending asks for just that: such writes always go to the end. Access
  // rights of new files come from the directory.
  static const DWORD access[] = {
    [DP_FILE_READ] = GENERIC_READ,
    [DP_FILE_WRITE] = GENERIC_WRITE,
    [DP_FILE_APPEND] = FILE_APPEND_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
  };
  static const DWORD disposition[] = {
    [DP_FILE_READ] = OPEN_EXISTING,
    [DP_FILE_WRITE] = CREATE_ALWAYS,
    [DP_FILE_APPEND] = OPEN_ALWAYS,
  };

  HANDLE handle;
  DPInt code = dpHandleOpen (&handle, path, access[mode], disposition[mode],
                             FILE_ATTRIBUTE_NORMAL);
  if (code != 0)
    {
      return code;
    }

  DPFile *opened = dpMemZalloc (sizeof (*opened));
  if (!opened)
    {
      CloseHandle (handle);

      return ERROR_NOT_ENOUGH_MEMORY;
    }

  opened->handle = handle;
  *file = opened;

  return 0;
}

DPInt
dpFileClose (DPFile *file)
{
  if (!file)
    {
      return 0;
    }

  DPInt code = CloseHandle (file->handle) ? 0 : (DPInt)GetLastError ();
  dpMemFree (file);

  return code;
}

DPInt
dpFileRead (DPFile *file, DPVoid *data, DPSize size, DPSize *got)
{
  DWORD part = size > MAXLONG ? MAXLONG : (DWORD)size;
  DWORD count = 0;
  BOOL done = ReadFile (file->handle, data, part, &count, NULL);
  *got = count;

  return done ? 0 : (DPInt)GetLastError ();
}

DPInt
dpFileWrite (DPFile *file, const DPVoid *data, DPSize size)
{
  const DPChar *left = data;
  while (size > 0)
    {
      DWORD part = size > MAXLONG ? MAXLONG : (DWORD)size;
      DWORD written = 0;
      if (!WriteFile (file->handle, left, part, &written, NULL))
        {
          return (DPInt)GetLastError ();
        }

      left += written;
      size -= written;
    }

  return 0;
}

DPInt
dpFileSeek (DPFile *file, DPQword offset)
{
  LARGE_INTEGER position;
  position.QuadPart = (LONGLONG)offset;

  return SetFilePointerEx (file->handle, position, NULL, FILE_BEGIN)
             ? 0
             : (DPInt)GetLastError ();
}

DPInt
dpFileSync (DPFile *file)
{
  return FlushFileBuffers (file->handle) ? 0 : (DPInt)GetLastError ();
}

static DPInt
dpInfoFromHandle (HANDLE handle, DPFileInfo *info)
{
  BY_HANDLE_FILE_INFORMATION details;
  if (!GetFileInformationByHandle (handle, &details))
    {
      return (DPInt)GetLastError ();
    }

  info->device = details.dwVolumeSerialNumber;
  info->index
      = ((DPQword)details.nFileIndexHigh << 32) | details.nFileIndexLow;
  info->size = ((DPQword)details.nFileSizeHigh << 32) | details.nFileSizeLow;

  return 0;
}

DPInt
dpFileInfo (DPFile *file, DPFileInfo *info)
{
  return dpInfoFromHandle (file->handle, info);
}

DPInt
dpPathInfo (const DPChar *path, DPFileInfo *info)
{
  HANDLE handle;
  DPInt code = dpHandleOpen (&handle, path, FILE_READ_ATTRIBUTES,
                             OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS);
  if (code == 0)
    {
      code = dpInfoFromHandle (handle, info);
      CloseHandle (handle);
    }

  return code;
}

DPInt
dpPathRemove (const DPChar *path)
{
  DPInt code = 0;
  WCHAR *wide = dpWidePath (path, &code);
  if (wide && !DeleteFileW (wide))
    {
      code = (DPInt)GetLastError ();
    }

  dpMemFree (wide);

  return code;
}

DPInt
dpPathRename (const DPChar *from, const DPChar *to)
{
  DPInt code = 0;
  WCHAR *source = dpWidePath (from, &code);
  WCHAR *target = source ? dpWidePath (to, &code) : NULL;
  if (target && !MoveFileExW (source, target, MOVEFILE_REPLACE_EXISTING))
    {
      // A target somebody reads cannot be replaced, but removed.
      code = (DPInt)GetLastError ();
      if (code == ERROR_ACCESS_DENIED && DeleteFileW (target)
          && MoveFileExW (source, target, MOVEFILE_REPLACE_EXISTING))
        {
          code = 0;
        }
    }

  dpMemFree (source);
  dpMemFree (target);

  return code;
}

DPBool
dpPathMissing (DPInt code)
{
  return code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Directories and paths
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPBool
dpIsSeparator (DPChar c)
{
  return c == '\\' || c == '/';
}

DPInt
dpDirCreate (const DPChar *path)
{
  DPInt code = 0;
  WCHAR *wide = dpWidePath (path, &code);
  if (wide && !CreateDirectoryW (wide, NULL))
    {
      code = (DPInt)GetLastError ();
    }

  dpMemFree (wide);

  return code == ERROR_ALREADY_EXISTS ? dpDirCheck (path) : code;
}

DPInt
dpDirCheck (const DPChar *path)
{
  DPInt code = 0;
  WCHAR *wide = dpWidePath (path, &code);
  if (!wide)
    {
      return code;
    }

  DWORD attributes = GetFileAttributesW (wide);
  if (attributes == INVALID_FILE_ATTRIBUTES)
    {
      code = (DPInt)GetLastError ();
    }
  else if (!(attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
      code = ERROR_DIRECTORY;
    }

  dpMemFree (wide);

  return code;
}

const DPChar *
dpPathBase (const DPChar *path)
{
  const DPChar *base = path;
  for (; *path != '\0'; ++path)
    {
      if (dpIsSeparator (*path) || *path == ':')
        {
          base = path + 1;
        }
    }

  return base;
}

DPVoid
dpPathResolve (const DPChar *path, DPChar *out)
{
  dpStrFmt (out, DP_PATH_MAX, "%s", path);

  HANDLE handle;
  if (dpHandleOpen (&handle, path, FILE_READ_ATTRIBUTES, OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS)
      != 0)
    {
      return;
    }

  WCHAR real[DP_PATH_MAX];
  DWORD length
      = GetFinalPathNameByHandleW (handle, real, DP_COUNTOF (real), 0);
  CloseHandle (handle);
  if (length == 0 || length >= DP_COUNTOF (real))
    {
      return;
    }

  // The result starts with "\\?\", or "\\?\UNC\" for "\\".
  WCHAR *start = real;
  if (wcsncmp (real, L"\\\\?\\UNC\\", 8) == 0)
    {
      start = real + 6;
      start[0] = L'\\';
    }
  else if (wcsncmp (real, L"\\\\?\\", 4) == 0)
    {
      start = real + 4;
    }

  if (!dpNarrow (start, out, DP_PATH_MAX))
    {
      dpStrFmt (out, DP_PATH_MAX, "%s", path);
    }
}

/* Makes a path absolute, starting at the current directory. */
static DPBool
dpPathFull (const DPChar *path, DPChar *out, DPSize size)
{
  DPInt code;
  WCHAR full[DP_PATH_MAX];
  WCHAR *wide = dpWide (path, &code);
  if (!wide)
    {
      return DP_FALSE;
    }

  DWORD length = GetFullPathNameW (wide, DP_COUNTOF (full), full, NULL);
  dpMemFree (wide);

  return length > 0 && length < DP_COUNTOF (full)
         && dpNarrow (full, out, size);
}

DPBool
dpPathJoin (const DPChar *dir, const DPChar *path, DPChar *out, DPSize size)
{
  if (!dir)
    {
      return dpPathFull (path, out, size);
    }

  DPBool absolute
      = dpIsSeparator (path[0]) || (path[0] != '\0' && path[1] == ':');
  DPSize length = dpStrLen (dir);
  DPBool closed = length > 0 && dpIsSeparator (dir[length - 1]);
  if (!dpStrFmt (out, size, "%s%s%s", absolute ? "" : dir,
                 absolute || closed ? "" : "\\", path))
    {
      return DP_FALSE;
    }

  // Lists of processes may be shared with other systems.
  for (; *out != '\0'; ++out)
    {
      *out = *out == '/' ? '\\' : *out;
    }

  return DP_TRUE;
}
