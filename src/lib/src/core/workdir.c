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

#include "core/workdir.h"
#include "core/spec.h"
#include "plat/common.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Makes a path absolute and checks that it is a directory. */
static DPStatus
dpWorkdirUse (const DPChar *dir, DPChar *out, DPError *error)
{
  if (!dpPathJoin (NULL, dir, out, DP_PATH_MAX))
    {
      return dpFail (error, DP_EARG, "Path of the directory is too long: %s",
                     dir);
    }

  DPInt code = dpDirCheck (out);

  return code == 0 ? DP_OK
                   : dpFailSys (error, DP_ESYS, code,
                                "Cannot use working directory %s", out);
}

DPStatus
dpWorkdirFind (const DPChar *dir, DPChar *out, DPError *error)
{
  DPChar path[DP_PATH_MAX];
  if (dir)
    {
      return dpWorkdirUse (dir, out, error);
    }

  if (dpEnvGet ("DPAL_HOME", path, sizeof (path)))
    {
      return dpWorkdirUse (path, out, error);
    }

  if (dpEnvHome (path, sizeof (path)))
    {
      if (!dpPathJoin (path, ".dpal", out, DP_PATH_MAX))
        {
          return dpFail (error, DP_EARG, "Path of the home is too long");
        }

      DPInt code = dpDirCreate (out);

      return code == 0
                 ? DP_OK
                 : dpFailSys (error, DP_ESYS, code, "Cannot create %s", out);
    }

  return dpWorkdirUse (".", out, error);
}

DPInt
dpLogDirCreate (const DPChar *workdir)
{
  DPChar path[DP_PATH_MAX];

  return dpPathJoin (workdir, "log", path, sizeof (path))
             ? dpDirCreate (path)
             : dpSysPathTooLong ();
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPStatus
dpWorkdir (const DPChar *dir, DPChar *out, DPSize size, DPError *error)
{
  DPChar path[DP_PATH_MAX];
  DPError ignored;
  error = error ? error : &ignored;

  DPStatus status = dpWorkdirFind (dir, path, error);
  if (status == DP_OK && !dpStrFmt (out, size, "%s", path))
    {
      status = dpFail (error, DP_EARG, "Path of the directory is too long");
    }

  return status;
}

DPStatus
dpLogPath (const DPChar *workdir, const DPChar *name, DPOutput output,
           DPChar *out, DPSize size)
{
  if (!dpNameValid (name))
    {
      return DP_EARG;
    }

  DPChar relative[DP_NAME_MAX + sizeof ("log/-out.log")];
  dpStrFmt (relative, sizeof (relative), "log/%s-%s.log", name,
            output == DP_STDOUT ? "out" : "err");

  return dpPathJoin (workdir, relative, out, size) ? DP_OK : DP_EARG;
}
