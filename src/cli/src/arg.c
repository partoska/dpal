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

#include "arg.h"
#include "plat.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DPC_LINES_DEFAULT (10)
#define DPC_LINES_MAX (999999999)
#define DPC_TIMEOUT_DEFAULT (30)
#define DPC_TIMEOUT_MAX (1000000)

/* Options without a letter. */
#define DPC_OPT_NO_FOLLOW ('\1')
#define DPC_OPT_DETACH ('\2')
#define DPC_OPT_TIMEOUT ('\3')
#define DPC_OPT_RELOAD ('\4')
#define DPC_OPT_DRY_RUN ('\5')

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

typedef struct DPCOption
{
  DPChar letter;
  const DPChar *name;
  DPBool hasValue;
  DPCCommand command; /* The option is this command, or DPC_NONE. */
} DPCOption;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Variables
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static const DPCOption DPC_OPTIONS[] = {
  { 'h', "help", DP_FALSE, DPC_HELP },
  { 'V', "version", DP_FALSE, DPC_VERSION },
  { 'v', "", DP_FALSE, DPC_VERSION },
  { 'C', "control", DP_FALSE, DPC_CONTROL },
  { 'l', "list", DP_FALSE, DPC_LIST },
  { 's', "start", DP_FALSE, DPC_START },
  { 't', "stop", DP_FALSE, DPC_STOP },
  { 'r', "restart", DP_FALSE, DPC_RESTART },
  { 'c', "create", DP_FALSE, DPC_CREATE },
  { 'd', "delete", DP_FALSE, DPC_DELETE },
  { 'i', "import", DP_TRUE, DPC_IMPORT },
  { 'i', "ini", DP_TRUE, DPC_IMPORT },
  { DPC_OPT_RELOAD, "reload", DP_FALSE, DPC_RELOAD },
  { 'e', "export", DP_TRUE, DPC_EXPORT },
  { 'p', "persist", DP_FALSE, DPC_PERSIST },
  { 'k', "kill", DP_FALSE, DPC_KILL },
  { 'L', "log", DP_FALSE, DPC_LOG },
  { 'D', "dir", DP_TRUE, DPC_NONE },
  { 'a', "all", DP_FALSE, DPC_NONE },
  { 'a', "auto-start", DP_FALSE, DPC_NONE },
  { 'f', "force", DP_FALSE, DPC_NONE },
  { 'F', "format", DP_TRUE, DPC_NONE },
  { 'n', "lines", DP_TRUE, DPC_NONE },
  { 'w', "wait", DP_FALSE, DPC_NONE },
  { DPC_OPT_TIMEOUT, "timeout", DP_TRUE, DPC_NONE },
  { DPC_OPT_NO_FOLLOW, "no-follow", DP_FALSE, DPC_NONE },
  { DPC_OPT_DETACH, "detach", DP_FALSE, DPC_NONE },
  { DPC_OPT_DRY_RUN, "dry-run", DP_FALSE, DPC_NONE },
};

static const DPChar DPC_UNKNOWN[] = "Unknown argument(s)";

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Options
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static const DPCOption *
dpcFindLetter (DPChar letter)
{
  for (DPSize i = 0; i < DP_COUNTOF (DPC_OPTIONS); ++i)
    {
      if (DPC_OPTIONS[i].letter == letter && letter >= ' ')
        {
          return &DPC_OPTIONS[i];
        }
    }

  return NULL;
}

/* Finds an option by its name or an unambiguous start of it. */
static const DPCOption *
dpcFindName (const DPChar *name, DPSize length)
{
  const DPCOption *found = NULL;
  for (DPSize i = 0; i < DP_COUNTOF (DPC_OPTIONS); ++i)
    {
      const DPCOption *option = &DPC_OPTIONS[i];
      if (!dpcStrEqualN (option->name, name, length))
        {
          continue;
        }

      if (option->name[length] == '\0')
        {
          return option;
        }

      if (found && found->letter != option->letter)
        {
          return NULL;
        }

      found = option;
    }

  return found;
}

static const DPChar *
dpcSetCommand (DPCArgs *args, DPCCommand command)
{
  // With these, --ini tells which list to use instead of importing one.
  DPBool lists = command == DPC_CONTROL || command == DPC_RELOAD;
  DPBool listed = args->command == DPC_CONTROL || args->command == DPC_RELOAD;
  if (listed && (command == DPC_IMPORT || command == args->command))
    {
      return NULL;
    }

  if (args->command != DPC_NONE && !(lists && args->command == DPC_IMPORT))
    {
      return "Too many commands";
    }

  args->command = command;

  return NULL;
}

/* Applies an option. Returns what is wrong, or NULL. */
static const DPChar *
dpcApply (DPCArgs *args, const DPCOption *option, const DPChar *value)
{
  switch (option->letter)
    {
    case 'D':
      args->dir = value;
      break;
    case 'i':
    case 'e':
      args->path = value;
      break;
    case 'a':
      args->all = DP_TRUE;
      break;
    case 'w':
      args->wait = DP_TRUE;
      break;
    case DPC_OPT_NO_FOLLOW:
      args->noFollow = DP_TRUE;
      break;
    case DPC_OPT_DRY_RUN:
      args->dryRun = DP_TRUE;
      break;
    case DPC_OPT_DETACH:
      args->detach = DP_TRUE;
      break;
    case 'F':
      args->formatSet = DP_TRUE;
      if (!dpcFormatFind (value, &args->format))
        {
          return "Invalid output format";
        }
      break;
    case 'n':
      args->linesSet = DP_TRUE;
      if (!dpcStrToNum (value, DPC_LINES_MAX, &args->lines))
        {
          return "Invalid number of lines";
        }
      break;
    case DPC_OPT_TIMEOUT:
      args->timeoutSet = DP_TRUE;
      if (!dpcStrToNum (value, DPC_TIMEOUT_MAX, &args->timeout))
        {
          return "Invalid number of seconds";
        }
      break;
    default:
      break;
    }

  return option->command == DPC_NONE ? NULL
                                     : dpcSetCommand (args, option->command);
}

/* Parses "--name", "--name=value" or "--name value". */
static const DPChar *
dpcParseLong (DPCArgs *args, DPInt argc, DPChar *argv[], DPInt *index)
{
  const DPChar *name = argv[*index] + 2;
  const DPChar *equals = dpcStrFind (name, '=');
  const DPCOption *option = dpcFindName (name, equals ? (DPSize)(equals - name)
                                                      : dpcStrLen (name));
  if (!option || (equals && !option->hasValue))
    {
      return DPC_UNKNOWN;
    }

  const DPChar *value = equals ? equals + 1 : NULL;
  if (option->hasValue && !value)
    {
      if (*index + 1 == argc)
        {
          return DPC_UNKNOWN;
        }

      value = argv[++*index];
    }

  return dpcApply (args, option, value);
}

/* Parses "-abc", "-ovalue" or "-o value". */
static const DPChar *
dpcParseShort (DPCArgs *args, DPInt argc, DPChar *argv[], DPInt *index)
{
  for (const DPChar *letter = argv[*index] + 1; *letter != '\0'; ++letter)
    {
      const DPCOption *option = dpcFindLetter (*letter);
      if (!option)
        {
          return DPC_UNKNOWN;
        }

      if (!option->hasValue)
        {
          const DPChar *problem = dpcApply (args, option, NULL);
          if (problem)
            {
              return problem;
            }

          continue;
        }

      if (letter[1] != '\0')
        {
          return dpcApply (args, option, letter + 1);
        }

      return *index + 1 < argc ? dpcApply (args, option, argv[++*index])
                               : DPC_UNKNOWN;
    }

  return NULL;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Checks
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Tells whether a command takes processes, or --all. */
static DPBool
dpcTakesTargets (DPCCommand command)
{
  return command == DPC_LIST || command == DPC_START || command == DPC_STOP
         || command == DPC_RESTART || command == DPC_DELETE
         || command == DPC_LOG;
}

static DPBool
dpcTakesWait (DPCCommand command)
{
  return command == DPC_START || command == DPC_STOP || command == DPC_RESTART
         || command == DPC_KILL;
}

static const DPChar *
dpcCheckOptions (const DPCArgs *args)
{
  if (args->command != DPC_LOG && (args->linesSet || args->noFollow))
    {
      return "Options --lines and --no-follow require --log";
    }

  if (args->formatSet
      && (args->command == DPC_LOG || args->command == DPC_CONTROL))
    {
      return "Option --format cannot be used with --log and --control";
    }

  if (args->wait && !dpcTakesWait (args->command))
    {
      return "Option --wait requires --start, --stop, --restart or --kill";
    }

  if (args->timeoutSet && !args->wait)
    {
      return "Option --timeout requires --wait";
    }

  if (args->detach && args->command != DPC_CONTROL)
    {
      return "Option --detach requires --control";
    }

  if (args->dryRun && args->command != DPC_RELOAD)
    {
      return "Option --dry-run requires --reload";
    }

  return NULL;
}

static const DPChar *
dpcCheck (const DPCArgs *args)
{
  if (args->command == DPC_NONE)
    {
      return "Missing command";
    }

  if (args->command == DPC_HELP || args->command == DPC_VERSION)
    {
      return NULL;
    }

  const DPChar *problem = dpcCheckOptions (args);
  if (problem)
    {
      return problem;
    }

  if (args->command == DPC_CREATE)
    {
      return args->operandCount > 0 ? NULL : "Missing process definition";
    }

  if (dpcTakesTargets (args->command) && !args->all)
    {
      return args->operandCount > 0 ? NULL : "No processes specified";
    }

  return args->operandCount == 0 ? NULL : "Unexpected processes";
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

const DPChar *
dpcArgParse (DPCArgs *args, DPInt argc, DPChar *argv[])
{
  const DPCArgs defaults
      = { .lines = DPC_LINES_DEFAULT, .timeout = DPC_TIMEOUT_DEFAULT };
  *args = defaults;

  // Operands are gathered at the start of the array, over arguments that
  // have been parsed already.
  args->operands = argv + 1;

  DPBool options = DP_TRUE;
  for (DPInt i = 1; i < argc; ++i)
    {
      const DPChar *problem = NULL;
      if (!options || argv[i][0] != '-' || argv[i][1] == '\0')
        {
          args->operands[args->operandCount++] = argv[i];
          continue;
        }

      if (dpcStrEqual (argv[i], "--"))
        {
          options = DP_FALSE;
          continue;
        }

      problem = argv[i][1] == '-' ? dpcParseLong (args, argc, argv, &i)
                                  : dpcParseShort (args, argc, argv, &i);
      if (problem || args->command == DPC_HELP || args->command == DPC_VERSION)
        {
          return problem;
        }

      options = args->command != DPC_CREATE;
    }

  return dpcCheck (args);
}
