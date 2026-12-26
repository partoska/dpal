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

#include "core/spec.h"
#include "core/error.h"
#include "plat/common.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Names
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPBool
dpIsLetter (DPChar c)
{
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static DPBool
dpIsNameChar (DPChar c)
{
  return dpIsLetter (c) || (c >= '0' && c <= '9') || c == '_' || c == '-';
}

DPBool
dpNameValid (const DPChar *name)
{
  if (!dpIsLetter (name[0]))
    {
      return DP_FALSE;
    }

  DPSize length = 1;
  while (dpIsNameChar (name[length]))
    {
      ++length;
    }

  return name[length] == '\0' && length < DP_NAME_MAX;
}

DPVoid
dpNameDerive (const DPChar *app, DPChar *out)
{
  const DPChar *base = dpPathBase (app);
  dpStrFmt (out, DP_NAME_MAX, "%s", base[0] != '\0' ? base : "p");

  for (DPChar *c = out; *c != '\0'; ++c)
    {
      if (!dpIsNameChar (*c))
        {
          *c = '_';
        }
    }

  if (!dpIsLetter (out[0]))
    {
      out[0] = 'p';
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Specifications
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpSpecInit (DPSpec *spec)
{
  const DPSpec defaults = { .id = DP_ID_ANY, .logRotation = 1 };
  *spec = defaults;
}

DPStatus
dpSpecCheck (const DPSpec *spec, DPError *error)
{
  if (spec->name && !dpNameValid (spec->name))
    {
      return dpFail (error, DP_EARG,
                     "Invalid process name \"%s\": it has to start with a "
                     "letter, followed by letters, digits, _ and -, %d "
                     "characters at most",
                     spec->name, DP_NAME_MAX - 1);
    }

  const DPChar *name = spec->name ? spec->name : "process";
  if (spec->id < DP_ID_ANY)
    {
      return dpFail (error, DP_EARG, "%s: Invalid identifier %d", name,
                     spec->id);
    }

  const DPChar *base = spec->app ? dpPathBase (spec->app) : "";
  if (base[0] == '\0' || dpStrEqual (base, ".") || dpStrEqual (base, ".."))
    {
      return dpFail (error, DP_EARG, "%s: No executable to run", name);
    }

  if (!spec->dir || spec->dir[0] == '\0')
    {
      return dpFail (error, DP_EARG, "%s: No directory to run in", name);
    }

  if (dpStrLen (spec->app) >= DP_PATH_MAX
      || dpStrLen (spec->dir) >= DP_PATH_MAX)
    {
      return dpFail (error, DP_EARG, "%s: Path is too long", name);
    }

  if (!spec->args || !spec->args[0])
    {
      return dpFail (error, DP_EARG,
                     "%s: No arguments; the first one is the program name",
                     name);
    }

  for (const DPChar *const *env = spec->envs; env && *env; ++env)
    {
      // A comma would end the name in the INI file.
      const DPChar *end = dpStrFindAny (*env, "=,");
      if (!end || *end != '=' || end == *env)
        {
          return dpFail (error, DP_EARG,
                         "%s: Invalid environment variable \"%s\"", name,
                         *env);
        }
    }

  if (spec->logRotation > DP_LOG_ROTATION_MAX)
    {
      return dpFail (error, DP_EARG, "%s: At most %d rotated logs are kept",
                     name, DP_LOG_ROTATION_MAX);
    }

  return DP_OK;
}

static DPSize
dpListCount (const DPChar *const *list)
{
  DPSize count = 0;
  while (list && list[count])
    {
      ++count;
    }

  return count;
}

static DPSize
dpListLen (const DPChar *const *list)
{
  DPSize length = 0;
  for (; list && *list; ++list)
    {
      length += dpStrLen (*list) + 1;
    }

  return length;
}

/* Copies a string to the free space at *next and moves that behind it. */
static const DPChar *
dpPackStr (DPChar **next, const DPChar *str)
{
  DPSize size = dpStrLen (str) + 1;
  DPChar *copy = *next;
  dpMemMove (copy, str, size);
  *next += size;

  return copy;
}

static const DPChar *const *
dpPackList (const DPChar **slots, DPChar **next, const DPChar *const *list)
{
  DPSize count = dpListCount (list);
  for (DPSize i = 0; i < count; ++i)
    {
      slots[i] = dpPackStr (next, list[i]);
    }

  slots[count] = NULL;

  return slots;
}

DPSpec *
dpSpecDup (const DPSpec *spec, const DPChar *name)
{
  // One block holds the structure, then the lists, then the characters.
  DPSize argCount = dpListCount (spec->args) + 1;
  DPSize envCount = dpListCount (spec->envs) + 1;
  DPSize head
      = sizeof (*spec) + (argCount + envCount) * sizeof (const DPChar *);
  DPSize chars = dpStrLen (name) + 1 + dpStrLen (spec->app) + 1
                 + dpStrLen (spec->dir) + 1 + dpListLen (spec->args)
                 + dpListLen (spec->envs);

  DPSpec *copy = dpMemZalloc (head + chars);
  if (!copy)
    {
      return NULL;
    }

  const DPChar **slots = (const DPChar **)(copy + 1);
  DPChar *next = (DPChar *)copy + head;

  *copy = *spec;
  copy->name = dpPackStr (&next, name);
  copy->app = dpPackStr (&next, spec->app);
  copy->dir = dpPackStr (&next, spec->dir);
  copy->args = dpPackList (slots, &next, spec->args);
  copy->envs = dpPackList (slots + argCount, &next, spec->envs);

  return copy;
}

static DPBool
dpListEqual (const DPChar *const *a, const DPChar *const *b)
{
  DPSize count = dpListCount (a);
  if (dpListCount (b) != count)
    {
      return DP_FALSE;
    }

  for (DPSize i = 0; i < count; ++i)
    {
      if (!dpStrEqual (a[i], b[i]))
        {
          return DP_FALSE;
        }
    }

  return DP_TRUE;
}

DPBool
dpSpecSameProgram (const DPSpec *a, const DPSpec *b)
{
  return dpStrEqual (a->app, b->app) && dpStrEqual (a->dir, b->dir)
         && dpListEqual (a->args, b->args) && dpListEqual (a->envs, b->envs);
}

DPBool
dpSpecSameLimits (const DPSpec *a, const DPSpec *b)
{
  return a->maxMemory == b->maxMemory && a->logMaxSize == b->logMaxSize
         && a->logRotation == b->logRotation && a->restartSec == b->restartSec
         && a->stopSec == b->stopSec;
}
