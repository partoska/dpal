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

/* Follower of log files: last lines, rotation, incomplete lines. */

#include "dptest.h"

#define LINE_MAX_DELIVERED (4096)

static DPChar workdir[DP_PATH_MAX];
static DPChar output[200000];
static DPTail *tail;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Helpers
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Collects "name|line" for standard output, "name!line" for error. */
static DPBool
collect (DPVoid *user, const DPChar *name, DPOutput stream, const DPChar *line,
         DPSize size)
{
  (void)user;
  DPSize used = strlen (output);
  snprintf (output + used, sizeof (output) - used, "%s%c%.*s\n", name,
            stream == DP_STDOUT ? '|' : '!', (DPInt)size, line);

  return DP_TRUE;
}

/* Checks what has been delivered since the last time. */
#define EXPECT(expected)                                                      \
  do                                                                          \
    {                                                                         \
      DP_ASSERT_STR (output, expected);                                       \
      output[0] = '\0';                                                       \
    }                                                                         \
  while (0)

#define POLL(expected)                                                        \
  do                                                                          \
    {                                                                         \
      DP_ASSERT_EQ (dpTailPoll (tail), DP_OK);                                \
      EXPECT (expected);                                                      \
    }                                                                         \
  while (0)

static const DPChar *
logPath (const DPChar *name, DPOutput stream)
{
  static DPChar path[DP_PATH_MAX];
  dpLogPath (workdir, name, stream, path, sizeof (path));

  return path;
}

static DPVoid
append (const DPChar *name, const DPChar *text)
{
  dpTestWrite (logPath (name, DP_STDOUT), "ab", text);
}

static DPVoid
rotated (const DPChar *name, DPInt index, DPChar *path)
{
  snprintf (path, DP_PATH_MAX, "%s.%d", logPath (name, DP_STDOUT), index);
}

/* Rotates as the library does, keeping count files. */
static DPVoid
rotate (const DPChar *name, DPInt count)
{
  DPChar from[DP_PATH_MAX];
  DPChar to[DP_PATH_MAX];
  for (DPInt i = count - 1; i > 0; --i)
    {
      rotated (name, i, to);
      rotated (name, i - 1, from);
      dpPathRename (from, to);
    }

  rotated (name, 0, to);
  dpPathRename (logPath (name, DP_STDOUT), to);
  append (name, "");
}

static DPVoid
begin (const DPChar *name, DPSize lines)
{
  tail = dpTailInit (workdir, collect, NULL);
  DP_ASSERT_EQ (dpTailAdd (tail, name), DP_OK);
  DP_ASSERT_EQ (dpTailStart (tail, lines), DP_OK);
}

static DPVoid
end (DPVoid)
{
  dpTailDestroy (tail);
  tail = NULL;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Tests
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
testFollow (DPVoid)
{
  append ("web", "l1\nl2\nl3\n");
  tail = dpTailInit (workdir, collect, NULL);
  DP_ASSERT_EQ (dpTailAdd (tail, "web"), DP_OK);
  DP_ASSERT_EQ (dpTailAdd (tail, "worker"), DP_OK);
  DP_ASSERT_EQ (dpTailAdd (tail, "web"), DP_OK);
  DP_ASSERT_EQ (dpTailAdd (tail, "../web"), DP_EARG);
  DP_ASSERT_STR (dpTailError (tail)->message,
                 "Invalid process name \"../web\"");

  DP_ASSERT_EQ (dpTailStart (tail, 2), DP_OK);
  EXPECT ("web|l2\nweb|l3\n");
  POLL ("");

  // A log appearing later is delivered whole.
  dpTestWrite (logPath ("web", DP_STDERR), "ab", "boom\n");
  POLL ("web!boom\n");
  append ("worker", "w1\n");
  append ("web", "x\n");
  POLL ("web|x\nworker|w1\n");
  end ();
}

static DPVoid
testIncomplete (DPVoid)
{
  append ("part", "");
  begin ("part", 10);
  append ("part", "par");
  POLL ("");
  append ("part", "tial\n");
  POLL ("part|partial\n");

  // A prompt is delivered in the end; its newline makes no empty line.
  append ("part", "prompt> ");
  POLL ("");
  POLL ("part|prompt> \n");
  append ("part", "\nnext\n\n");
  POLL ("part|next\npart|\n");

  append ("part", "last words");
  POLL ("");
  DP_ASSERT_EQ (dpTailFlush (tail), DP_OK);
  EXPECT ("part|last words\n");
  end ();
}

static DPVoid
testReplaced (DPVoid)
{
  append ("moved", "a\n");
  begin ("moved", 0);
  dpPathRemove (logPath ("moved", DP_STDOUT));
  POLL ("");
  append ("moved", "fresh\n");
  POLL ("moved|fresh\n");

  // Emptied in place.
  dpTestWrite (logPath ("moved", DP_STDOUT), "wb", "re\n");
  POLL ("moved|re\n");
  end ();
}

static DPVoid
testLongLines (DPVoid)
{
  static DPChar line[LINE_MAX_DELIVERED + 101];
  static DPChar expected[2 * LINE_MAX_DELIVERED + 400];

  append ("long", "");
  begin ("long", 0);
  memset (line, 'x', LINE_MAX_DELIVERED + 100);
  append ("long", line);
  append ("long", "\n");
  line[LINE_MAX_DELIVERED] = '\0';
  append ("long", line);
  append ("long", "\n");
  snprintf (expected, sizeof (expected), "long|%s\nlong|%.100s\nlong|%s\n",
            line, line, line);
  POLL (expected);
  end ();
}

static DPVoid
testRotation (DPVoid)
{
  append ("chain", "start\n");
  begin ("chain", 1);
  EXPECT ("chain|start\n");

  append ("chain", "before\nspl");
  rotate ("chain", 3);
  append ("chain", "it\nafter\n");
  POLL ("chain|before\nchain|split\nchain|after\n");

  // Several times between two polls.
  append ("chain", "x1\n");
  rotate ("chain", 3);
  append ("chain", "x2\n");
  rotate ("chain", 3);
  append ("chain", "x3\n");
  POLL ("chain|x1\nchain|x2\nchain|x3\n");

  // So often that the file read last is gone. Only two files are kept from
  // now on, and the library removes the others then.
  DPChar excess[DP_PATH_MAX];
  rotated ("chain", 2, excess);
  dpPathRemove (excess);
  append ("chain", "y1\n");
  rotate ("chain", 2);
  append ("chain", "y2\n");
  rotate ("chain", 2);
  append ("chain", "y3\n");
  rotate ("chain", 2);
  append ("chain", "y4\n");
  POLL ("chain|y1\nchain|y2\nchain|y3\nchain|y4\n");
  end ();
}

static DPVoid
testRotatedBefore (DPVoid)
{
  // Rotated files from before the start are not new.
  append ("stale", "old\n");
  rotate ("stale", 2);
  dpPathRemove (logPath ("stale", DP_STDOUT));
  begin ("stale", 10);
  POLL ("");
  append ("stale", "a\n");
  rotate ("stale", 2);
  append ("stale", "b\n");
  POLL ("stale|a\nstale|b\n");
  end ();
}

static DPVoid
backlog (const DPChar *const files[], DPSize lines, const DPChar *expected)
{
  DPChar path[DP_PATH_MAX];
  dpTestWrite (logPath ("solo", DP_STDOUT), "wb", files[0]);
  for (DPInt i = 0; i < 3; ++i)
    {
      rotated ("solo", i, path);
      dpPathRemove (path);
    }

  for (DPInt i = 1; files[i]; ++i)
    {
      rotated ("solo", i - 1, path);
      dpTestWrite (path, "wb", files[i]);
    }

  begin ("solo", lines);
  DP_ASSERT_EQ (dpTailFlush (tail), DP_OK);
  EXPECT (expected);
  end ();
}

static DPVoid
testLastLines (DPVoid)
{
  const DPChar *const three[] = { "a\nb\nc\n", NULL };
  backlog (three, 0, "");
  backlog (three, 1, "solo|c\n");
  backlog (three, 100, "solo|a\nsolo|b\nsolo|c\n");

  const DPChar *const open[] = { "a\nb", NULL };
  backlog (open, 1, "solo|b\n");

  const DPChar *const blank[] = { "a\n\n", NULL };
  backlog (blank, 2, "solo|a\nsolo|\n");

  const DPChar *const nothing[] = { "", NULL };
  backlog (nothing, 10, "");

  // From the current file to the oldest one.
  const DPChar *const rotations[] = { "e\nf\n", "c\nd", "a\nb\n", NULL };
  backlog (rotations, 1, "solo|f\n");
  backlog (rotations, 4, "solo|b\nsolo|c\nsolo|de\nsolo|f\n");
  backlog (rotations, 100, "solo|a\nsolo|b\nsolo|c\nsolo|de\nsolo|f\n");

  const DPChar *const empty[] = { "", "x\ny\n", NULL };
  backlog (empty, 1, "solo|y\n");
  backlog (empty, 2, "solo|x\nsolo|y\n");
}

static DPVoid
testManyLines (DPVoid)
{
  static DPChar content[60000];
  static DPChar expected[60000];
  DPSize used = 0;
  DPSize wanted = 0;
  for (DPInt i = 0; i < 3000; ++i)
    {
      used += (DPSize)snprintf (content + used, sizeof (content) - used,
                                "line %d\n", i);
      if (i >= 2000)
        {
          wanted += (DPSize)snprintf (expected + wanted,
                                      sizeof (expected) - wanted,
                                      "solo|line %d\n", i);
        }
    }

  const DPChar *const files[] = { content, NULL };
  backlog (files, 1000, expected);
}

DPInt
main (DPVoid)
{
  strcpy (workdir, dpTestDir ("tail"));

  DP_RUN (testFollow);
  DP_RUN (testIncomplete);
  DP_RUN (testReplaced);
  DP_RUN (testLongLines);
  DP_RUN (testRotation);
  DP_RUN (testRotatedBefore);
  DP_RUN (testLastLines);
  DP_RUN (testManyLines);

  DP_SUMMARY ();
}
