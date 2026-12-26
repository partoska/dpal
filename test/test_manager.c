/*
 * Daemon Pal - Compact user-space tool/library for process management.
 * Copyright (C) 2024-2026 Fabrika Charvat s.r.o.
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

/* Manager in the calling program: process lists, supervision, logs. The
 * processes it runs are this program again, see behave(). */

#include "dptest.h"

#include <signal.h>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#define WAIT_MAX (10000)

/* Path of a log in the working directory /w, and one that does not exist. */
#ifdef _WIN32
#define DP_IN_W(name) "\\w\\log\\" name
#define DP_NO_SUCH "no\\such"
#else
#define DP_IN_W(name) "/w/log/" name
#define DP_NO_SUCH "no/such"
#endif

static DPChar workdir[DP_PATH_MAX];
static const DPChar *program;
static DPManager *manager;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Processes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* What the program does as a managed process. */
static DPInt
behave (const DPChar *how, DPChar **more)
{
#ifdef _WIN32
  // Text mode would write CRLF.
  _setmode (_fileno (stdout), _O_BINARY);
#endif

  if (strcmp (how, "talk") == 0)
    {
      const DPChar *value = getenv ("DPTEST_VALUE");
      printf ("out %s\n", value ? value : "unset");
      fprintf (stderr, "err\n");

      return 0;
    }

  if (strcmp (how, "args") == 0)
    {
      for (; *more; ++more)
        {
          printf ("<%s>\n", *more);
        }

      return 0;
    }

  if (strcmp (how, "chat") == 0)
    {
      for (;;)
        {
          printf ("some words\n");
          fflush (stdout);
          dpTimeSleep (20);
        }
    }

  if (strcmp (how, "fail") == 0)
    {
      return 7;
    }

#ifndef _WIN32
  if (strcmp (how, "mule") == 0)
    {
      signal (SIGTERM, SIG_IGN);
    }

  if (strcmp (how, "stubborn") == 0)
    {
      // The shell and its child both ignore the signal.
      return system ("trap '' TERM; echo ready; sleep 60; sleep 60");
    }
#endif

  printf ("ready\n");
  fflush (stdout);
  dpTimeSleep (60000);

  return 0;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Helpers
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
begin (DPVoid)
{
  manager = dpInit (workdir);
  DP_ASSERT (manager != NULL);
}

static DPVoid
end (DPVoid)
{
  dpDestroy (manager);
  manager = NULL;
}

static DPId
add (const DPChar *name, const DPChar *how, DPDword restartSec,
     DPDword stopSec)
{
  const DPChar *args[] = { "dptest", "behave", how, NULL };
  const DPChar *envs[] = { "DPTEST_VALUE=a=b", NULL };
  DPSpec spec;
  dpSpecInit (&spec);
  spec.name = name;
  spec.app = program;
  spec.dir = ".";
  spec.args = args;
  spec.envs = envs;
  spec.restartSec = restartSec;
  spec.stopSec = stopSec;

  DPId id = -5;
  DP_ASSERT_EQ (dpAdd (manager, &spec, &id), DP_OK);

  return id;
}

static DPInfo
infoOf (const DPChar *target)
{
  DPInfo info;
  memset (&info, 0, sizeof (info));
  DP_ASSERT_EQ (dpFind (manager, target, &info), DP_OK);

  return info;
}

/* Runs the manager until a process is in a state. */
static DPBool
runUntil (const DPChar *target, DPState state)
{
  DPQword deadline = dpTimeNow () + WAIT_MAX;
  while (infoOf (target).state != state)
    {
      if (dpTimeNow () >= deadline || !dpRun (manager, 100))
        {
          return DP_FALSE;
        }
    }

  return DP_TRUE;
}

/* Runs the manager until a log has a text. */
static DPBool
runUntilLogged (const DPChar *name, DPOutput output, const DPChar *text)
{
  DPChar path[DP_PATH_MAX];
  dpLogPath (workdir, name, output, path, sizeof (path));

  DPQword deadline = dpTimeNow () + WAIT_MAX;
  while (!strstr (dpTestRead (path), text))
    {
      if (dpTimeNow () >= deadline || !dpRun (manager, 100))
        {
          return DP_FALSE;
        }
    }

  return DP_TRUE;
}

static const DPChar *
pathOf (const DPChar *name)
{
  static DPChar path[DP_PATH_MAX];
  dpPathJoin (workdir, name, path, sizeof (path));

  return path;
}

/* Appends a process to dpal.ini in the working directory. */
static DPVoid
list (const DPChar *name, const DPChar *how, const DPChar *more)
{
  DPChar text[DP_PATH_MAX + 256];
  snprintf (text, sizeof (text),
            "[%s]\nApp=%s\nDir=.\nArg=dptest\nArg=behave\nArg=%s\n%s\n", name,
            program, how, more);
  dpTestWrite (pathOf ("dpal.ini"), "ab", text);
}

static DPVoid
listNothing (DPVoid)
{
  dpTestWrite (pathOf ("dpal.ini"), "wb", "");
}

/* Reloads dpal.ini and describes what has changed, e.g. "+new ~old ". */
static const DPChar *
reload (DPDword flags)
{
  static DPChar text[1024];
  DPChangeList changes;
  text[0] = '\0';
  DP_ASSERT_EQ (dpReload (manager, NULL, flags, &changes), DP_OK);
  for (DPSize i = 0; i < changes.count; ++i)
    {
      DPSize length = strlen (text);
      snprintf (text + length, sizeof (text) - length, "%c%s ",
                " +~!-"[changes.items[i].kind], changes.items[i].info.name);
    }

  dpChangeListFree (&changes);

  return text;
}

/* Runs the manager until it has a number of processes. */
static DPBool
runUntilCount (DPSize count)
{
  DPQword deadline = dpTimeNow () + WAIT_MAX;
  while (dpCount (manager) != count)
    {
      if (dpTimeNow () >= deadline || !dpRun (manager, 100))
        {
          return DP_FALSE;
        }
    }

  return DP_TRUE;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Tests - Process list
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
testAdd (DPVoid)
{
  begin ();
  DPId first = add ("one", "stay", 0, 0);
  DP_ASSERT_EQ (first, 1);
  DP_ASSERT_EQ (add (NULL, "stay", 0, 0), 2);
  DP_ASSERT_EQ (add (NULL, "stay", 0, 0), 3);
  DP_ASSERT_EQ (dpCount (manager), 3);
  DP_ASSERT_STR (infoOf ("3").name + strlen (infoOf ("2").name), "-1");

  const DPChar *args[] = { "x", NULL };
  DPSpec spec;
  dpSpecInit (&spec);
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_EARG);
  spec.app = "x";
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_EARG);
  spec.dir = ".";
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_EARG);
  spec.args = args;
  spec.name = "one";
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_EEXIST);
  DP_ASSERT_STR (dpError (manager)->message, "one: The name is taken");
  spec.name = "a b";
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_EARG);

  // A taken identifier moves to the next free one.
  DPId id;
  spec.name = "moved";
  spec.id = 1;
  DP_ASSERT_EQ (dpAdd (manager, &spec, &id), DP_OK);
  DP_ASSERT_EQ (id, 4);

  DPInfo info;
  DP_ASSERT_EQ (dpFind (manager, "nope", &info), DP_EMISSING);
  DP_ASSERT_EQ (dpFind (manager, "1x", &info), DP_EMISSING);
  DP_ASSERT_EQ (dpRemove (manager, 77), DP_EMISSING);
  DP_ASSERT_EQ (dpRemove (manager, first), DP_OK);
  DP_ASSERT (dpAt (manager, 0, &info));
  DP_ASSERT_EQ (info.id, 2);
  DP_ASSERT (!dpAt (manager, 3, &info));
  end ();
}

static DPVoid
testLoad (DPVoid)
{
  // A mark at the start, CRLF, no newline at the end, an empty argument.
  begin ();
  dpTestWrite (pathOf ("a.ini"), "wb",
               "\xEF\xBB\xBF[a]\r\nApp=x\r\nDir=/\r\nArg=x\r\nArg=\r\n"
               "Env=(Name=K,Value=(v,w))\r\nStopSec=5");
  DP_ASSERT_EQ (dpLoad (manager, pathOf ("a.ini")), DP_OK);
  DP_ASSERT_EQ (dpSave (manager, pathOf ("b.ini")), DP_OK);
  DP_ASSERT_STR (strchr (dpTestRead (pathOf ("b.ini")), '['),
                 "[a]\nId=0\nApp=x\nDir=/\nArg=x\nArg=\n"
                 "Env=(Name=K,Value=(v,w))\nStopSec=5\n\n");
  end ();

  // What was saved loads again.
  begin ();
  DP_ASSERT_EQ (dpLoad (manager, pathOf ("b.ini")), DP_OK);
  DP_ASSERT_EQ (dpCount (manager), 1);
  end ();
}

static DPVoid
testLoadErrors (DPVoid)
{
  begin ();
  dpTestWrite (pathOf ("bad.ini"), "wb",
               "[a]\nApp=x\nDir=/\nArg=x\n[b]\nApp=x\n\n; c\nDir\n");
  DP_ASSERT_EQ (dpLoad (manager, pathOf ("bad.ini")), DP_ESYNTAX);
  DP_ASSERT_EQ (dpError (manager)->line, 9);
  DP_ASSERT_STR (dpError (manager)->message, "Line 9: Expected Key=Value");
  DP_ASSERT_EQ (dpCount (manager), 1);

  dpTestWrite (pathOf ("bad.ini"), "wb", "\n[b]\nApp=x\nDir=/\n");
  DP_ASSERT_EQ (dpLoad (manager, pathOf ("bad.ini")), DP_ESYNTAX);
  DP_ASSERT_EQ (dpError (manager)->line, 2);

  DP_ASSERT_EQ (dpLoad (manager, pathOf ("missing.ini")), DP_ESYS);
  DP_ASSERT (dpError (manager)->code != 0);
  end ();
}

static DPVoid
testSaveRefuses (DPVoid)
{
  begin ();
  dpTestWrite (pathOf ("dpal.ini"), "wb", "; kept\n");
  const DPChar *args[] = { "x", "two\nlines", NULL };
  DPSpec spec;
  dpSpecInit (&spec);
  spec.app = "x";
  spec.dir = ".";
  spec.args = args;
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_OK);
  DP_ASSERT_EQ (dpSave (manager, NULL), DP_EARG);
  DP_ASSERT_STR (dpTestRead (pathOf ("dpal.ini")), "; kept\n");
  end ();
  dpPathRemove (pathOf ("dpal.ini"));
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Tests - Supervision
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
testOutput (DPVoid)
{
  begin ();
  DPId id = add ("talk", "talk", 60, 0);
  DP_ASSERT_EQ (dpStart (manager, id), DP_OK);
  DP_ASSERT_EQ (infoOf ("talk").state, DP_RUNNING);
  DP_ASSERT (infoOf ("talk").pid > 0);
  DP_ASSERT (runUntil ("talk", DP_WAITING));

  // All of the output is there once the end is known.
  DPChar path[DP_PATH_MAX];
  dpLogPath (workdir, "talk", DP_STDOUT, path, sizeof (path));
  DP_ASSERT (strstr (dpTestRead (path), "out a=b") != NULL);
  dpLogPath (workdir, "talk", DP_STDERR, path, sizeof (path));
  DP_ASSERT (strstr (dpTestRead (path), "err") != NULL);

  DPInfo info = infoOf ("talk");
  DP_ASSERT_EQ (info.exit, DP_EXIT_CODE);
  DP_ASSERT_EQ (info.code, 0);
  DP_ASSERT_EQ (info.pid, DP_PID_NONE);
  DP_ASSERT_EQ (info.restarts, 0);

  DP_ASSERT_EQ (dpRemove (manager, id), DP_EACTIVE);
  DP_ASSERT_EQ (dpStop (manager, id), DP_OK);
  DP_ASSERT_EQ (infoOf ("talk").state, DP_STOPPED);
  end ();
}

static DPVoid
testArguments (DPVoid)
{
  begin ();
  const DPChar *args[]
      = { "dptest",    "behave",       "args",      "two words",
          "",          "say \"hi\"",   "back\\",    "a b\\",
          "a\\\"b\\c", "%PATH% $HOME", "* & | > ^", NULL };
  DPSpec spec;
  dpSpecInit (&spec);
  spec.name = "args";
  spec.app = program;
  spec.dir = ".";
  spec.args = args;
  spec.restartSec = 60;
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_OK);
  DP_ASSERT_EQ (dpStart (manager, 1), DP_OK);
  DP_ASSERT (runUntil ("args", DP_WAITING));

  DPChar path[DP_PATH_MAX];
  dpLogPath (workdir, "args", DP_STDOUT, path, sizeof (path));
  DP_ASSERT_STR (dpTestRead (path),
                 "<two words>\n<>\n<say \"hi\">\n<back\\>\n<a b\\>\n"
                 "<a\\\"b\\c>\n<%PATH% $HOME>\n<* & | > ^>\n");
  end ();
}

static DPVoid
testRestarts (DPVoid)
{
  begin ();
  DPQword start = dpTimeNow ();
  DP_ASSERT_EQ (dpStart (manager, add ("fail", "fail", 0, 0)), DP_OK);
  while (infoOf ("fail").restarts < 2 && dpTimeNow () - start < WAIT_MAX)
    {
      dpRun (manager, 100);
    }

  // Without a delay it is still not started more than once a second.
  DPQword took = dpTimeNow () - start;
  DP_ASSERT (took >= 1900 && took < 5000);
  DP_ASSERT_EQ (infoOf ("fail").exit, DP_EXIT_CODE);
  DP_ASSERT_EQ (infoOf ("fail").code, 7);
  dpStop (manager, 1);
  DP_ASSERT (runUntil ("fail", DP_STOPPED));
  end ();
}

static DPVoid
testStartFails (DPVoid)
{
  begin ();
  const DPChar *args[] = { "x", NULL };
  DPSpec spec;
  dpSpecInit (&spec);
  spec.name = "gone";
  spec.app = "/no/such/program";
  spec.dir = ".";
  spec.args = args;
  spec.restartSec = 60;
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_OK);
  DP_ASSERT_EQ (dpStart (manager, 1), DP_ESTART);
  DP_ASSERT (dpError (manager)->code != 0);

  DPInfo info = infoOf ("gone");
  DP_ASSERT_EQ (info.state, DP_WAITING);
  DP_ASSERT_EQ (info.exit, DP_EXIT_START);
  DP_ASSERT (strstr (info.reason, "Cannot run /no/such/program: ") != NULL);
  DP_ASSERT_EQ (dpStop (manager, 1), DP_OK);

  spec.name = "lost";
  spec.dir = "no/such/dir";
  DP_ASSERT_EQ (dpAdd (manager, &spec, NULL), DP_OK);
  DP_ASSERT_EQ (dpStart (manager, 2), DP_ESTART);
  DP_ASSERT (strstr (infoOf ("lost").reason, "Cannot enter no/such/dir: ")
             != NULL);
  end ();
}

static DPVoid
testStopAndRestart (DPVoid)
{
  begin ();
  DPId id = add ("stay", "stay", 0, 1);
  DP_ASSERT_EQ (dpStart (manager, id), DP_OK);
  DPInt pid = infoOf ("stay").pid;
  DP_ASSERT_EQ (dpStart (manager, id), DP_OK);
  DP_ASSERT_EQ (infoOf ("stay").pid, pid);

  DP_ASSERT_EQ (dpRestart (manager, id), DP_OK);
  DP_ASSERT_EQ (infoOf ("stay").state, DP_STOPPING);
  DP_ASSERT (runUntil ("stay", DP_RUNNING));
  DP_ASSERT (infoOf ("stay").pid != pid);
  DP_ASSERT_EQ (infoOf ("stay").restarts, 1);

  DP_ASSERT_EQ (dpStop (manager, id), DP_OK);
  DP_ASSERT (runUntil ("stay", DP_STOPPED));
  DP_ASSERT_EQ (infoOf ("stay").pid, DP_PID_NONE);
  end ();
}

#ifndef _WIN32
static DPVoid
testStopSec (DPVoid)
{
  begin ();
  DPId patient = add ("patient", "stubborn", 0, 0);
  DPId strict = add ("strict", "stubborn", 0, 1);
  DP_ASSERT_EQ (dpStart (manager, patient), DP_OK);
  DP_ASSERT_EQ (dpStart (manager, strict), DP_OK);
  DP_ASSERT (runUntilLogged ("patient", DP_STDOUT, "ready"));
  DP_ASSERT (runUntilLogged ("strict", DP_STDOUT, "ready"));

  DPQword start = dpTimeNow ();
  dpStop (manager, patient);
  dpStop (manager, strict);
  DP_ASSERT (runUntil ("strict", DP_STOPPED));
  DP_ASSERT (dpTimeNow () - start < 3000);
  end ();
}
#endif

static DPVoid
testShutdown (DPVoid)
{
  begin ();
  dpStart (manager, add ("last", "stay", 0, 1));
  DP_ASSERT (runUntilLogged ("last", DP_STDOUT, "ready"));
  dpShutdown (manager);
  DPQword start = dpTimeNow ();
  while (dpRun (manager, -1) && dpTimeNow () - start < WAIT_MAX)
    {
    }

  DP_ASSERT_EQ (dpError (manager)->status, DP_OK);
  DP_ASSERT_EQ (infoOf ("last").state, DP_STOPPED);
  DP_ASSERT_EQ (dpStart (manager, 1), DP_ESTART);
  end ();
}

static DPVoid
testServeOnce (DPVoid)
{
  begin ();
  DP_ASSERT_EQ (dpServe (manager), DP_OK);
  DPManager *second = dpInit (workdir);
  DP_ASSERT_EQ (dpServe (second), DP_ETAKEN);
  end ();
  DP_ASSERT_EQ (dpServe (second), DP_OK);
  dpDestroy (second);

  DPClient *client = dpClientInit ();
  DP_ASSERT_EQ (dpClientOpen (client, workdir), DP_EOFFLINE);
  DPInfoList list;
  DP_ASSERT_EQ (dpClientList (client, NULL, &list), DP_EOFFLINE);
  dpClientDestroy (client);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Tests - Paths
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Tests - Reload
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
testReload (DPVoid)
{
  begin ();
  listNothing ();
  list ("same", "stay", "RestartSec=60\n");
  list ("tuned", "stay", "");
  list ("edited", "stay", "");
  list ("idle", "stay", "");
  list ("gone", "stay", "");
  list ("dropped", "stay", "");
  DP_ASSERT_STR (reload (DP_RELOAD_START),
                 "+same +tuned +edited +idle +gone +dropped ");
  DP_ASSERT_STR (reload (0), "");
  DP_ASSERT (runUntilLogged ("edited", DP_STDOUT, "ready"));
  DP_ASSERT (runUntilLogged ("gone", DP_STDOUT, "ready"));
  dpStop (manager, infoOf ("idle").id);
  dpStop (manager, infoOf ("dropped").id);
  DP_ASSERT (runUntil ("idle", DP_STOPPED));
  DP_ASSERT (runUntil ("dropped", DP_STOPPED));

  DPInt same = infoOf ("same").pid;
  DPInt tuned = infoOf ("tuned").pid;
  DPInt edited = infoOf ("edited").pid;
  DPId editedId = infoOf ("edited").id;
  listNothing ();
  list ("new", "stay", "");
  list ("idle", "stay", "Env=(Name=A,Value=1)\n");
  list ("edited", "stay", "Arg=more\nId=900\n");
  list ("tuned", "stay", "RestartSec=5\nLogMaxSize=100\nMaxMemory=1\n");
  list ("same", "stay", "RestartSec=60\n");

  // Nothing happens in a dry run.
  DP_ASSERT_STR (reload (DP_RELOAD_DRY_RUN | DP_RELOAD_START),
                 "+new -gone -dropped ~idle !edited ~tuned ");
  DP_ASSERT_EQ (dpCount (manager), 6);
  DP_ASSERT_EQ (infoOf ("gone").state, DP_RUNNING);
  DP_ASSERT_EQ (infoOf ("edited").state, DP_RUNNING);

  DP_ASSERT_STR (reload (0), "+new -gone -dropped ~idle !edited ~tuned ");
  DP_ASSERT_EQ (infoOf ("gone").state, DP_REMOVING);
  DP_ASSERT_EQ (infoOf ("new").state, DP_STOPPED);
  DP_ASSERT_EQ (infoOf ("idle").state, DP_STOPPED);
  DP_ASSERT_EQ (dpStart (manager, infoOf ("gone").id), DP_EACTIVE);
  DP_ASSERT_EQ (dpRestart (manager, infoOf ("gone").id), DP_EACTIVE);
  DP_ASSERT_EQ (dpRemove (manager, infoOf ("gone").id), DP_EACTIVE);

  // What is being removed is not saved, and all else is just as in the file.
  DP_ASSERT_EQ (dpSave (manager, NULL), DP_OK);
  DP_ASSERT (!strstr (dpTestRead (pathOf ("dpal.ini")), "[gone]"));
  DP_ASSERT (strstr (dpTestRead (pathOf ("dpal.ini")), "Arg=more") != NULL);
  DP_ASSERT_STR (reload (0), "");

  DP_ASSERT (runUntilCount (5));
  DP_ASSERT (runUntil ("edited", DP_RUNNING));
  DP_ASSERT (infoOf ("edited").pid != edited);
  DP_ASSERT_EQ (infoOf ("edited").id, editedId);
  DP_ASSERT_EQ (infoOf ("edited").restarts, 1);
  DP_ASSERT_EQ (infoOf ("same").pid, same);
  DP_ASSERT_EQ (infoOf ("same").restarts, 0);
  DP_ASSERT_EQ (infoOf ("tuned").pid, tuned);

  listNothing ();
  DP_ASSERT_STR (reload (0), "-same -tuned -edited -idle -new ");
  DP_ASSERT (runUntilCount (0));
  end ();
}

static DPVoid
testReloadErrors (DPVoid)
{
  begin ();
  listNothing ();
  list ("web", "stay", "");
  DP_ASSERT_STR (reload (DP_RELOAD_START), "+web ");

  static const struct
  {
    const DPChar *more;
    DPStatus status;
  } broken[] = {
    { "[late]\nApp=x\n", DP_ESYNTAX },
    { "[late]\nApp=x\nDir=.\nArg=x\n[late]\nApp=y\nDir=.\nArg=y\n",
      DP_EEXIST },
    { "[late]\nApp=x\nDir=.\nArg=x\nEnv=oops\n", DP_ESYNTAX },
    // The second one finds no identifier, after the first has been added.
    { "[a]\nId=2147483647\nApp=x\nDir=.\nArg=x\n"
      "[b]\nId=2147483647\nApp=x\nDir=.\nArg=x\n",
      DP_EARG },
  };
  for (DPSize i = 0; i < DP_COUNTOF (broken); ++i)
    {
      DPChangeList changes;
      dpTestWrite (pathOf ("dpal.ini"), "wb", broken[i].more);
      DP_ASSERT_EQ (dpReload (manager, NULL, 0, &changes), broken[i].status);
      DP_ASSERT_EQ (changes.count, 0);
      DP_ASSERT_EQ (dpCount (manager), 1);
      DP_ASSERT_EQ (infoOf ("web").state, DP_RUNNING);
    }

  // A missing file is not an empty one.
  DPChangeList changes;
  dpPathRemove (pathOf ("dpal.ini"));
  DP_ASSERT_EQ (dpReload (manager, NULL, 0, &changes), DP_ESYS);
  DP_ASSERT_EQ (dpReload (manager, "no/such", 0, &changes), DP_ESYS);
  DP_ASSERT_EQ (infoOf ("web").state, DP_RUNNING);
  DP_ASSERT (dpTestRead (pathOf ("dpal.ini"))[0] == '\0');

  dpShutdown (manager);
  dpRun (manager, 0);
  DP_ASSERT_EQ (dpReload (manager, NULL, 0, &changes), DP_ESTART);
  while (dpRun (manager, -1))
    {
    }

  end ();
}

static DPVoid
testReloadWaiting (DPVoid)
{
  begin ();
  listNothing ();
  list ("crash", "fail", "RestartSec=60\n");
  list ("slow", "fail", "RestartSec=60\n");
  DP_ASSERT_STR (reload (DP_RELOAD_START), "+crash +slow ");
  DP_ASSERT (runUntil ("crash", DP_WAITING));
  DP_ASSERT (runUntil ("slow", DP_WAITING));

  // The corrected program starts right away, and so does a shorter delay.
  listNothing ();
  list ("crash", "stay", "RestartSec=60\n");
  list ("slow", "fail", "");
  DP_ASSERT_STR (reload (0), "!crash ~slow ");
  DP_ASSERT_EQ (infoOf ("crash").state, DP_RUNNING);
  DPQword deadline = dpTimeNow () + WAIT_MAX;
  while (infoOf ("slow").restarts == 0 && dpTimeNow () < deadline)
    {
      dpRun (manager, 100);
    }

  DP_ASSERT (infoOf ("slow").restarts > 0);

  // Nothing to wait for: it is gone at once.
  listNothing ();
  list ("crash", "stay", "RestartSec=60\n");
  DP_ASSERT (runUntil ("slow", DP_WAITING));
  DP_ASSERT_STR (reload (0), "-slow ");
  DP_ASSERT_EQ (dpCount (manager), 1);
  listNothing ();
  reload (0);
  DP_ASSERT (runUntilCount (0));
  end ();
}

static DPVoid
testReloadLogs (DPVoid)
{
  begin ();
  listNothing ();
  list ("chat", "chat", "");
  DP_ASSERT_STR (reload (DP_RELOAD_START), "+chat ");
  DP_ASSERT (runUntilLogged ("chat", DP_STDOUT, "words\nsome words\nsome"));
  DPInt pid = infoOf ("chat").pid;

  // The log of the running process rotates from now on.
  listNothing ();
  list ("chat", "chat", "LogMaxSize=22\nLogRotation=2\n");
  DP_ASSERT_STR (reload (0), "~chat ");
  DPChar rotated[DP_PATH_MAX];
  dpLogPath (workdir, "chat", DP_STDOUT, rotated, sizeof (rotated));
  strcat (rotated, ".1");
  DPQword deadline = dpTimeNow () + WAIT_MAX;
  while (strcmp (dpTestRead (rotated), "some words\nsome words\n") != 0
         && dpTimeNow () < deadline)
    {
      dpRun (manager, 100);
    }

  DP_ASSERT_STR (dpTestRead (rotated), "some words\nsome words\n");
  DP_ASSERT_EQ (infoOf ("chat").pid, pid);
  listNothing ();
  reload (0);
  DP_ASSERT (runUntilCount (0));
  end ();
}

#ifndef _WIN32
/* A process that does not end when it is told to. */
static DPVoid
testReloadStubborn (DPVoid)
{
  begin ();
  listNothing ();
  list ("mule", "mule", "");
  DP_ASSERT_STR (reload (DP_RELOAD_START), "+mule ");
  DP_ASSERT (runUntilLogged ("mule", DP_STDOUT, "ready"));
  DPInt pid = infoOf ("mule").pid;

  // It is removed, but wanted again before it has ended.
  listNothing ();
  DP_ASSERT_STR (reload (0), "-mule ");
  DP_ASSERT_STR (reload (0), "");
  for (DPInt i = 0; i < 15; ++i)
    {
      dpRun (manager, 100);
    }

  DP_ASSERT_EQ (infoOf ("mule").state, DP_REMOVING);
  DP_ASSERT_EQ (infoOf ("mule").pid, pid);
  list ("mule", "stay", "");
  DP_ASSERT_STR (reload (DP_RELOAD_DRY_RUN), "!mule ");
  DP_ASSERT_EQ (infoOf ("mule").state, DP_REMOVING);
  DP_ASSERT_STR (reload (0), "!mule ");
  DP_ASSERT_EQ (infoOf ("mule").state, DP_STOPPING);
  DP_ASSERT_EQ (infoOf ("mule").pid, pid);

  // Only a StopSec has it killed, also when it comes that late.
  listNothing ();
  list ("mule", "stay", "StopSec=1\n");
  DP_ASSERT_STR (reload (0), "~mule ");
  DP_ASSERT (runUntil ("mule", DP_RUNNING));
  DP_ASSERT (infoOf ("mule").pid != pid);
  listNothing ();
  reload (0);
  DP_ASSERT (runUntilCount (0));
  end ();
}
#endif

static DPVoid
testPaths (DPVoid)
{
  DPChar path[DP_PATH_MAX];
  DPError error;
  DP_ASSERT_EQ (dpLogPath ("/w", "web", DP_STDOUT, path, sizeof (path)),
                DP_OK);
  DP_ASSERT_STR (path, DP_IN_W ("web-out.log"));
  DP_ASSERT_EQ (dpLogPath ("/w/", "web", DP_STDERR, path, sizeof (path)),
                DP_OK);
  DP_ASSERT_STR (path, DP_IN_W ("web-err.log"));
  DP_ASSERT_EQ (dpLogPath ("/w", "web", DP_STDOUT, path, 18), DP_EARG);
  DP_ASSERT_EQ (dpLogPath ("/w", "../web", DP_STDOUT, path, sizeof (path)),
                DP_EARG);
  DP_ASSERT_EQ (dpWorkdir ("no/such", path, sizeof (path), &error), DP_ESYS);
  DP_ASSERT (strstr (error.message, DP_NO_SUCH) != NULL);
  DP_ASSERT (!dpInit ("no/such"));
}

DPInt
main (DPInt argc, DPChar *argv[])
{
  if (argc >= 3 && strcmp (argv[1], "behave") == 0)
    {
      return behave (argv[2], argv + 3);
    }

  static DPChar self[DP_PATH_MAX];
  dpPathJoin (NULL, argv[0], self, sizeof (self));
  program = self;
  strcpy (workdir, dpTestDir ("manager"));

  DP_RUN (testPaths);
  DP_RUN (testAdd);
  DP_RUN (testLoad);
  DP_RUN (testLoadErrors);
  DP_RUN (testSaveRefuses);
  DP_RUN (testOutput);
  DP_RUN (testArguments);
  DP_RUN (testRestarts);
  DP_RUN (testStartFails);
  DP_RUN (testStopAndRestart);
#ifndef _WIN32
  DP_RUN (testStopSec);
#endif
  DP_RUN (testReload);
  DP_RUN (testReloadErrors);
  DP_RUN (testReloadWaiting);
  DP_RUN (testReloadLogs);
#ifndef _WIN32
  DP_RUN (testReloadStubborn);
#endif
  DP_RUN (testShutdown);
  DP_RUN (testServeOnce);

  DP_SUMMARY ();
}
