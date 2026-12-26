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

#include <stdlib.h>
#include <string.h>

#include "plat/common.h"
#include "plat/system.h"
#include "plat/win32/command.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Text that grows. */
typedef struct DPText
{
  WCHAR *data;
  DPSize length;
  DPSize capacity;
  DPInt code; /* First failure; nothing is added after it. */
} DPText;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Text
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Adds a character several times. The text stays terminated. */
static DPVoid
dpTextFill (DPText *text, WCHAR c, DPSize count)
{
  if (text->code != 0)
    {
      return;
    }

  if (text->length + count >= text->capacity)
    {
      DPSize capacity = (text->length + count + 1) * 2;
      WCHAR *data = dpMemRealloc (text->data, capacity * sizeof (*data));
      if (!data)
        {
          text->code = ERROR_NOT_ENOUGH_MEMORY;

          return;
        }

      text->data = data;
      text->capacity = capacity;
    }

  for (DPSize i = 0; i < count; ++i)
    {
      text->data[text->length++] = c;
    }

  text->data[text->length] = L'\0';
}

static DPVoid
dpTextAdd (DPText *text, const WCHAR *str)
{
  for (; *str != L'\0'; ++str)
    {
      dpTextFill (text, *str, 1);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Environment
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Measures the name of a variable "NAME=value". Hidden ones that keep the
 * directory of a drive start with a "=" of their own. */
static DPInt
dpEnvNameLength (const WCHAR *variable)
{
  const WCHAR *equals = variable[0] ? wcschr (variable + 1, L'=') : NULL;

  return equals ? (DPInt)(equals - variable) : (DPInt)wcslen (variable);
}

/* Orders variables by name, as the system wants them. */
static DPInt
dpEnvCompare (const WCHAR *a, const WCHAR *b)
{
  return CompareStringOrdinal (a, dpEnvNameLength (a), b, dpEnvNameLength (b),
                               TRUE)
         - CSTR_EQUAL;
}

static DPInt
dpEnvCompareItems (const DPVoid *a, const DPVoid *b)
{
  return dpEnvCompare (*(WCHAR *const *)a, *(WCHAR *const *)b);
}

/* Puts a variable into a list, over one of the same name. */
static DPVoid
dpEnvPut (WCHAR **list, DPSize *count, WCHAR *variable)
{
  for (DPSize i = 0; i < *count; ++i)
    {
      if (dpEnvCompare (list[i], variable) == 0)
        {
          list[i] = variable;

          return;
        }
    }

  list[(*count)++] = variable;
}

/* Merges variables into the environment of this process. */
static DPInt
dpEnvMerge (WCHAR **block, const DPChar *const *envs)
{
  DPSize added = 0;
  DPSize total = 0;
  WCHAR *current = GetEnvironmentStringsW ();
  for (WCHAR *item = current; item && *item; item += wcslen (item) + 1)
    {
      ++total;
    }

  while (envs && envs[added])
    {
      ++added;
    }

  DPText text = { 0 };
  DPSize count = 0;
  WCHAR **list = dpMemZalloc ((total + added + 1) * sizeof (*list));
  WCHAR **wide = dpMemZalloc ((added + 1) * sizeof (*wide));
  if (!current || !list || !wide)
    {
      text.code = ERROR_NOT_ENOUGH_MEMORY;
    }

  for (WCHAR *item = current; text.code == 0 && *item;
       item += wcslen (item) + 1)
    {
      list[count++] = item;
    }

  for (DPSize i = 0; i < added && text.code == 0; ++i)
    {
      wide[i] = dpWide (envs[i], &text.code);
      if (wide[i])
        {
          dpEnvPut (list, &count, wide[i]);
        }
    }

  if (text.code == 0)
    {
      qsort (list, count, sizeof (*list), dpEnvCompareItems);
    }

  for (DPSize i = 0; i < count; ++i)
    {
      dpTextAdd (&text, list[i]);
      dpTextFill (&text, L'\0', 1);
    }

  dpTextFill (&text, L'\0', 1);

  for (DPSize i = 0; wide && i < added; ++i)
    {
      dpMemFree (wide[i]);
    }

  dpMemFree (wide);
  dpMemFree (list);
  if (current)
    {
      FreeEnvironmentStringsW (current);
    }

  *block = text.data;

  return text.code;
}

/* Finds the value of a variable in a block, or NULL. */
static const WCHAR *
dpEnvFind (const WCHAR *block, const WCHAR *name)
{
  for (; *block; block += wcslen (block) + 1)
    {
      if (dpEnvCompare (block, name) == 0)
        {
          return block + dpEnvNameLength (block) + 1;
        }
    }

  return NULL;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Program
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPBool
dpWideEnds (const WCHAR *str, const WCHAR *end)
{
  DPSize length = wcslen (str);
  DPSize size = wcslen (end);

  return length >= size && _wcsicmp (str + length - size, end) == 0;
}

static DPBool
dpIsBatch (const WCHAR *program)
{
  return dpWideEnds (program, L".cmd") || dpWideEnds (program, L".bat");
}

/* Finds an executable file by the exact name in directories, or by its full
 * path when they are NULL. */
static WCHAR *
dpProgramFind (const WCHAR *dirs, const WCHAR *name)
{
  WCHAR found[DP_PATH_MAX];
  DWORD length = 0;
  if (dirs)
    {
      length = SearchPathW (dirs, name, NULL, DP_COUNTOF (found), found, NULL);
    }
  else
    {
      DWORD attributes = GetFileAttributesW (name);
      if (attributes != INVALID_FILE_ATTRIBUTES
          && !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        {
          length = GetFullPathNameW (name, DP_COUNTOF (found), found, NULL);
        }
    }

  return length > 0 && length < DP_COUNTOF (found) ? _wcsdup (found) : NULL;
}

/* Finds the program of a process as the search of a shell does: by a path
 * that starts at its directory, or else on the PATH it is going to have. */
static DPInt
dpProgramResolve (WCHAR **program, const DPSpec *spec, const DPChar *dir,
                  const WCHAR *envs)
{
  // The name as it is comes last: next to a program there may be a script
  // of the same name for other systems.
  static const WCHAR *const suffixes[]
      = { L".exe", L".com", L".cmd", L".bat", L"" };

  DPInt code = 0;
  DPChar path[DP_PATH_MAX];
  const DPChar *app = spec->app;
  const WCHAR *dirs = NULL;
  if (dpPathBase (app) == app)
    {
      dirs = dpEnvFind (envs, L"PATH");
      dirs = dirs ? dirs : L"";
    }
  else if (dpPathJoin (dir, app, path, sizeof (path)))
    {
      app = path;
    }
  else
    {
      return ERROR_FILENAME_EXCED_RANGE;
    }

  WCHAR *wide = dpWide (app, &code);
  if (!wide)
    {
      return code;
    }

  // A name with one of the endings is meant as it is.
  DPSize first = 0;
  for (DPSize i = 0; i + 1 < DP_COUNTOF (suffixes); ++i)
    {
      first
          = dpWideEnds (wide, suffixes[i]) ? DP_COUNTOF (suffixes) - 1 : first;
    }

  *program = NULL;
  for (DPSize i = first; i < DP_COUNTOF (suffixes) && !*program && code == 0;
       ++i)
    {
      DPText name = { 0 };
      dpTextAdd (&name, wide);
      dpTextAdd (&name, suffixes[i]);
      code = name.code;
      if (code == 0)
        {
          *program = dpProgramFind (dirs, name.data);
        }

      dpMemFree (name.data);
    }

  dpMemFree (wide);

  return code == 0 && !*program ? ERROR_FILE_NOT_FOUND : code;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Arguments
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Adds an argument the way programs take a command line apart: backslashes
 * count only in front of a quote, where each needs another one. */
static DPVoid
dpArgAdd (DPText *line, const WCHAR *arg)
{
  if (*arg != L'\0' && !wcspbrk (arg, L" \t\n\v\""))
    {
      dpTextAdd (line, arg);

      return;
    }

  DPSize slashes = 0;
  dpTextFill (line, L'"', 1);
  for (; *arg != L'\0'; ++arg)
    {
      if (*arg == L'\\')
        {
          ++slashes;
          continue;
        }

      dpTextFill (line, L'\\', *arg == L'"' ? slashes * 2 + 1 : slashes);
      dpTextFill (line, *arg, 1);
      slashes = 0;
    }

  dpTextFill (line, L'\\', slashes * 2);
  dpTextFill (line, L'"', 1);
}

/* Adds an argument for a batch file. The command interpreter must find
 * nothing in it that it would act upon. */
static DPVoid
dpArgAddBatch (DPText *line, const WCHAR *arg)
{
  if (wcspbrk (arg, L"\r\n"))
    {
      line->code = line->code ? line->code : ERROR_INVALID_PARAMETER;

      return;
    }

  DPSize slashes = 0;
  dpTextFill (line, L'"', 1);
  for (; *arg != L'\0'; ++arg)
    {
      if (*arg == L'%')
        {
          // Without this, %NAME% would become the value of a variable. The
          // addition is one that is always empty.
          dpTextAdd (line, L"%%cd:~,");
        }
      else if (*arg == L'"')
        {
          dpTextFill (line, L'\\', slashes);
          dpTextFill (line, L'"', 1);
        }

      slashes = *arg == L'\\' ? slashes + 1 : 0;
      dpTextFill (line, *arg, 1);
    }

  dpTextFill (line, L'\\', slashes);
  dpTextFill (line, L'"', 1);
}

static DPInt
dpLineBuild (WCHAR **line, const WCHAR *program, const DPSpec *spec)
{
  DPText text = { 0 };
  DPBool batch = dpIsBatch (program);
  if (batch)
    {
      dpTextAdd (&text, L"cmd.exe /e:ON /v:OFF /d /c \"");
      dpArgAddBatch (&text, program);
    }

  for (DPSize i = batch ? 1 : 0; spec->args[i] && text.code == 0; ++i)
    {
      WCHAR *arg = dpWide (spec->args[i], &text.code);
      if (!arg)
        {
          break;
        }

      if (text.length > 0)
        {
          dpTextFill (&text, L' ', 1);
        }

      if (batch)
        {
          dpArgAddBatch (&text, arg);
        }
      else
        {
          dpArgAdd (&text, arg);
        }

      dpMemFree (arg);
    }

  if (batch)
    {
      dpTextFill (&text, L'"', 1);
    }

  *line = text.data;

  return text.code;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPInt
dpCommandInit (DPCommand *command, const DPSpec *spec, const DPChar *dir)
{
  ZeroMemory (command, sizeof (*command));

  DPInt code = dpEnvMerge (&command->envs, spec->envs);
  if (code == 0)
    {
      code = dpProgramResolve (&command->program, spec, dir, command->envs);
    }

  if (code == 0)
    {
      code = dpLineBuild (&command->line, command->program, spec);
    }

  if (code == 0 && dpIsBatch (command->program))
    {
      // From the system directory, whatever the PATH says.
      WCHAR shell[MAX_PATH + 16];
      UINT length = GetSystemDirectoryW (shell, MAX_PATH);
      free (command->program);
      wcscpy (shell + length, L"\\cmd.exe");
      command->program = _wcsdup (shell);
      code = command->program ? 0 : ERROR_NOT_ENOUGH_MEMORY;
    }

  return code;
}

DPVoid
dpCommandFree (DPCommand *command)
{
  free (command->program);
  dpMemFree (command->line);
  dpMemFree (command->envs);
  ZeroMemory (command, sizeof (*command));
}
