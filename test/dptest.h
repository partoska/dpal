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

/*
 * Minimal in-process test framework: assertions count failures instead of
 * aborting, so one run reports every broken expectation.
 */

#ifndef DPTEST_H
#define DPTEST_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dpal.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Assertions
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPInt dpAssertions = 0;
static DPInt dpFailures = 0;

static inline DPVoid
dpAssertImpl (DPBool cond, const DPChar *expr, const DPChar *file, DPInt line)
{
  ++dpAssertions;
  if (!cond)
    {
      fprintf (stderr, "\n    assertion failed: %s (%s:%d)", expr, file, line);
      ++dpFailures;
    }
}

static inline DPVoid
dpAssertStrImpl (const DPChar *actual, const DPChar *expected,
                 const DPChar *file, DPInt line)
{
  ++dpAssertions;
  if (strcmp (actual, expected) != 0)
    {
      fprintf (stderr, "\n    (%s:%d) expected:\n%s\n    actual:\n%s\n", file,
               line, expected, actual);
      ++dpFailures;
    }
}

#define DP_ASSERT(cond) dpAssertImpl (!!(cond), #cond, __FILE__, __LINE__)
#define DP_ASSERT_EQ(a, b) DP_ASSERT ((a) == (b))
#define DP_ASSERT_STR(a, b) dpAssertStrImpl ((a), (b), __FILE__, __LINE__)

#define DP_RUN(fn)                                                            \
  do                                                                          \
    {                                                                         \
      DPInt failuresBefore = dpFailures;                                      \
      printf ("  %-48s", #fn);                                                \
      fflush (stdout);                                                        \
      fn ();                                                                  \
      printf ("%s\n", dpFailures == failuresBefore ? "ok" : "FAIL");          \
      fflush (stdout);                                                        \
    }                                                                         \
  while (0)

#define DP_SUMMARY()                                                          \
  do                                                                          \
    {                                                                         \
      printf ("\n%d assertions, %d failures\n", dpAssertions, dpFailures);    \
      return dpFailures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;                   \
    }                                                                         \
  while (0)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Files
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Creates an empty directory with a log directory for a test, next to the
 * test program. Returns its absolute path. */
static inline const DPChar *
dpTestDir (const DPChar *name)
{
  static DPChar path[DP_PATH_MAX];
  DPChar relative[128];
  DPChar logs[DP_PATH_MAX];
  snprintf (relative, sizeof (relative), "dptest-%s-%llu", name, dpTimeNow ());
  dpPathJoin (NULL, relative, path, sizeof (path));
  dpDirCreate (path);
  dpPathJoin (path, "log", logs, sizeof (logs));
  dpDirCreate (logs);

  return path;
}

/* Reads a file as a string, "" when it is missing. */
static inline const DPChar *
dpTestRead (const DPChar *path)
{
  static DPChar text[65536];
  DPSize size = 0;
  FILE *file = fopen (path, "rb");
  if (file)
    {
      size = fread (text, 1, sizeof (text) - 1, file);
      fclose (file);
    }

  text[size] = '\0';

  return text;
}

/* Writes a string to a file; mode as of fopen(). */
static inline DPVoid
dpTestWrite (const DPChar *path, const DPChar *mode, const DPChar *text)
{
  FILE *file = fopen (path, mode);
  DP_ASSERT (file != NULL);
  if (file)
    {
      fputs (text, file);
      fclose (file);
    }
}

#endif
