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

#include "core/ini.h"
#include "core/spec.h"
#include "plat/common.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Strings ending with NULL. */
typedef struct DPIniList
{
  const DPChar **items;
  DPSize count;
} DPIniList;

typedef enum DPIniKey
{
  DP_INI_APP = 0,
  DP_INI_DIR,
  DP_INI_ID,
  DP_INI_ARG,
  DP_INI_ENV,
  DP_INI_MAX_MEMORY,
  DP_INI_LOG_MAX_SIZE,
  DP_INI_LOG_ROTATION,
  DP_INI_RESTART_SEC,
  DP_INI_STOP_SEC,
  DP_INI_KEYS
} DPIniKey;

typedef struct DPIniParser
{
  DPIniFn fn;
  DPVoid *user;
  const DPLogger *logger;
  DPError *error;
  DPSize line;
  DPSize section;           /* Line of the section, 0 before the first. */
  DPBool seen[DP_INI_KEYS]; /* Keys the section has had. */
  DPSpec spec;              /* The section so far. */
  DPIniList args;
  DPIniList envs;
} DPIniParser;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Variables
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* A key may be shortened; the first one here that starts with it is meant. */
static const DPChar *const DP_INI_NAMES[DP_INI_KEYS] = {
  [DP_INI_APP] = "App",
  [DP_INI_DIR] = "Dir",
  [DP_INI_ID] = "Id",
  [DP_INI_ARG] = "Arg",
  [DP_INI_ENV] = "Env",
  [DP_INI_MAX_MEMORY] = "MaxMemory",
  [DP_INI_LOG_MAX_SIZE] = "LogMaxSize",
  [DP_INI_LOG_ROTATION] = "LogRotation",
  [DP_INI_RESTART_SEC] = "RestartSec",
  [DP_INI_STOP_SEC] = "StopSec",
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Parsing
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Records a failure on a line. */
static DPStatus
dpIniFail (DPIniParser *parser, DPSize line, const DPChar *message)
{
  dpFail (parser->error, DP_ESYNTAX, "Line %lu: %s", (DPULong)line, message);
  parser->error->line = line;

  return DP_ESYNTAX;
}

static DPBool
dpIniListAdd (DPIniList *list, const DPChar *item)
{
  const DPChar **items
      = dpMemRealloc (list->items, (list->count + 2) * sizeof (*items));
  if (!items)
    {
      return DP_FALSE;
    }

  items[list->count++] = item;
  items[list->count] = NULL;
  list->items = items;

  return DP_TRUE;
}

/* Turns "(Name=PORT,Value=8080)" into "PORT=8080", in place. Returns NULL
 * when it looks different. */
static const DPChar *
dpIniParseEnv (DPChar *value)
{
  static const DPChar NAME[] = "(Name=";
  static const DPChar VALUE[] = ",Value=";

  DPSize length = dpStrLen (value);
  if (!dpStrStarts (value, NAME) || value[length - 1] != ')')
    {
      return NULL;
    }

  value[length - 1] = '\0';
  DPChar *name = value + sizeof (NAME) - 1;
  DPChar *comma = dpStrFind (name, ',');
  if (!comma || comma == name || !dpStrStarts (comma, VALUE))
    {
      return NULL;
    }

  const DPChar *content = comma + sizeof (VALUE) - 1;
  comma[0] = '=';
  dpMemMove (comma + 1, content, dpStrLen (content) + 1);

  return name;
}

/* Reads a number; what follows the digits is ignored. */
static DPStatus
dpIniParseNum (DPIniParser *parser, const DPChar *value, DPQword max,
               DPQword *number)
{
  *number = dpStrToNum (value, NULL);

  return *number <= max
             ? DP_OK
             : dpIniFail (parser, parser->line, "Number is out of range");
}

static DPStatus
dpIniParseValue (DPIniParser *parser, DPIniKey key, DPChar *value)
{
  DPSpec *spec = &parser->spec;
  DPStatus status = DP_OK;
  DPQword number = 0;
  const DPChar *env = NULL;

  switch (key)
    {
    case DP_INI_APP:
      spec->app = value;
      break;

    case DP_INI_DIR:
      spec->dir = value;
      break;

    case DP_INI_ARG:
      if (!dpIniListAdd (&parser->args, value))
        {
          return dpFailMem (parser->error);
        }
      break;

    case DP_INI_ENV:
      env = dpIniParseEnv (value);
      if (!env)
        {
          return dpIniFail (parser, parser->line,
                            "Expected Env=(Name=...,Value=...)");
        }

      if (!dpIniListAdd (&parser->envs, env))
        {
          return dpFailMem (parser->error);
        }
      break;

    case DP_INI_ID:
      status = dpIniParseNum (parser, value, 0x7fffffff, &number);
      spec->id = (DPId)number;
      break;

    case DP_INI_MAX_MEMORY:
      spec->maxMemory = dpStrToNum (value, NULL);
      break;

    case DP_INI_LOG_MAX_SIZE:
      spec->logMaxSize = dpStrToNum (value, NULL);
      break;

    case DP_INI_LOG_ROTATION:
      status = dpIniParseNum (parser, value, DP_LOG_ROTATION_MAX, &number);
      spec->logRotation = (DPDword)number;
      break;

    case DP_INI_RESTART_SEC:
      status = dpIniParseNum (parser, value, 0xffffffff, &number);
      spec->restartSec = (DPDword)number;
      break;

    case DP_INI_STOP_SEC:
      status = dpIniParseNum (parser, value, 0xffffffff, &number);
      spec->stopSec = (DPDword)number;
      break;

    default:
      break;
    }

  return status;
}

static DPIniKey
dpIniFindKey (const DPChar *name)
{
  DPSize key = 0;
  while (key < DP_INI_KEYS && !dpStrStarts (DP_INI_NAMES[key], name))
    {
      ++key;
    }

  return (DPIniKey)key;
}

static DPStatus
dpIniParsePair (DPIniParser *parser, DPChar *line)
{
  DPChar *equals = dpStrFind (line, '=');
  if (!equals || equals == line)
    {
      return dpIniFail (parser, parser->line, "Expected Key=Value");
    }

  *equals = '\0';
  DPChar *value = equals + 1;

  DPIniKey key = dpIniFindKey (line);
  DPBool list = key == DP_INI_ARG || key == DP_INI_ENV;

  // An argument can be empty, the rest makes no sense without a value.
  if (value[0] == '\0' && key != DP_INI_ARG)
    {
      return dpIniFail (parser, parser->line, "Expected a value after =");
    }

  if (key == DP_INI_KEYS || parser->section == 0)
    {
      dpLog (parser->logger, DP_LOG_WARNING, "Line %lu: %s is ignored",
             (DPULong)parser->line, line);

      return DP_OK;
    }

  if (parser->seen[key] && !list)
    {
      dpLog (parser->logger, DP_LOG_WARNING,
             "Line %lu: %s is set twice, the last one is used",
             (DPULong)parser->line, line);
    }

  parser->seen[key] = DP_TRUE;

  return dpIniParseValue (parser, key, value);
}

/* Delivers the section that ends here, if any. */
static DPStatus
dpIniEndSection (DPIniParser *parser)
{
  if (parser->section == 0)
    {
      return DP_OK;
    }

  if (!parser->spec.app || !parser->spec.dir || parser->args.count == 0)
    {
      return dpIniFail (parser, parser->section,
                        "A process needs App, Dir and at least one Arg");
    }

  parser->spec.args = parser->args.items;
  parser->spec.envs = parser->envs.items;

  DPStatus status = parser->fn (parser->user, &parser->spec);
  if (status != DP_OK)
    {
      parser->error->line = parser->section;
    }

  return status;
}

static DPStatus
dpIniParseSection (DPIniParser *parser, DPChar *line)
{
  DPStatus status = dpIniEndSection (parser);
  if (status != DP_OK)
    {
      return status;
    }

  parser->section = parser->line;
  parser->args.count = 0;
  parser->envs.count = 0;
  for (DPSize i = 0; i < DP_INI_KEYS; ++i)
    {
      parser->seen[i] = DP_FALSE;
    }

  if (parser->envs.items)
    {
      parser->envs.items[0] = NULL;
    }

  DPSize length = dpStrLen (line);
  if (line[length - 1] != ']')
    {
      return dpIniFail (parser, parser->line, "Expected ] at the end");
    }

  line[length - 1] = '\0';
  dpSpecInit (&parser->spec);
  parser->spec.id = 0;
  parser->spec.name = line + 1;

  return dpNameValid (parser->spec.name)
             ? DP_OK
             : dpIniFail (parser, parser->line, "Invalid process name");
}

static DPStatus
dpIniParseLine (DPIniParser *parser, DPChar *line)
{
  switch (line[0])
    {
    case '\0':
    case ';':
    case '#':
      return DP_OK;
    case '[':
      return dpIniParseSection (parser, line);
    default:
      return dpIniParsePair (parser, line);
    }
}

DPStatus
dpIniParse (DPBuffer *text, DPIniFn fn, DPVoid *user, const DPLogger *logger,
            DPError *error)
{
  DPIniParser parser
      = { .fn = fn, .user = user, .logger = logger, .error = error };

  // The last line may lack its newline.
  dpBufferAdd (text, "\n", 1);
  if (text->failed)
    {
      return dpFailMem (error);
    }

  // Some editors mark UTF-8 files at the start.
  DPStatus status = DP_OK;
  DPChar *line
      = text->data + (dpStrStarts (text->data, "\xEF\xBB\xBF") ? 3 : 0);
  DPChar *end = text->data + text->size;
  while (status == DP_OK && line < end)
    {
      DPChar *newline = dpMemFind (line, '\n', (DPSize)(end - line));
      DPChar *stop = newline;
      if (stop > line && stop[-1] == '\r')
        {
          --stop;
        }

      *stop = '\0';
      ++parser.line;
      status = dpIniParseLine (&parser, line);
      line = newline + 1;
    }

  if (status == DP_OK)
    {
      status = dpIniEndSection (&parser);
    }

  dpMemFree (parser.args.items);
  dpMemFree (parser.envs.items);

  return status;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Writing
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPBool
dpIniFits (const DPChar *value)
{
  return !dpStrFindAny (value, "\r\n");
}

/* Writes a number unless it is the default. */
static DPVoid
dpIniAddNum (DPBuffer *text, const DPChar *key, DPQword number,
             DPQword standard)
{
  if (number != standard)
    {
      dpBufferAddAll (text, key, "=", NULL);
      dpBufferAddNum (text, number);
      dpBufferAddAll (text, "\n", NULL);
    }
}

DPVoid
dpIniBegin (DPBuffer *text)
{
  dpBufferAddAll (
      text, "; This file was generated by Daemon Pal v" DP_VERSION ".\n",
      "; More info at <https://lab.partoska.com/dpal>\n", "\n", NULL);
}

DPStatus
dpIniAdd (DPBuffer *text, const DPSpec *spec, DPError *error)
{
  DPBool fits = dpIniFits (spec->app) && dpIniFits (spec->dir);

  dpBufferAddAll (text, "[", spec->name, "]\nId=", NULL);
  dpBufferAddNum (text, (DPQword)spec->id);
  dpBufferAddAll (text, "\nApp=", spec->app, "\nDir=", spec->dir, "\n", NULL);

  for (const DPChar *const *arg = spec->args; *arg; ++arg)
    {
      fits = fits && dpIniFits (*arg);
      dpBufferAddAll (text, "Arg=", *arg, "\n", NULL);
    }

  for (const DPChar *const *env = spec->envs; env && *env; ++env)
    {
      const DPChar *equals = dpStrFind (*env, '=');
      fits = fits && dpIniFits (*env);
      dpBufferAddAll (text, "Env=(Name=", NULL);
      dpBufferAdd (text, *env, (DPSize)(equals - *env));
      dpBufferAddAll (text, ",Value=", equals + 1, ")\n", NULL);
    }

  dpIniAddNum (text, "MaxMemory", spec->maxMemory, 0);
  dpIniAddNum (text, "LogMaxSize", spec->logMaxSize, 0);
  dpIniAddNum (text, "LogRotation", spec->logRotation, 1);
  dpIniAddNum (text, "RestartSec", spec->restartSec, 0);
  dpIniAddNum (text, "StopSec", spec->stopSec, 0);
  dpBufferAddAll (text, "\n", NULL);

  return fits ? DP_OK
              : dpFail (error, DP_EARG,
                        "%s: Values with a line break cannot be saved",
                        spec->name);
}
