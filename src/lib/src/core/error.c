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

#include "core/error.h"
#include "plat/common.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpFailV (DPError *error, DPStatus status, DPInt code, const DPChar *fmt,
         DPVaList args)
{
  // The arguments may point into the record, so it is written at the end.
  DPChar message[DP_ERROR_MAX];
  dpStrFmtV (message, sizeof (message), fmt, args);

  error->status = status;
  error->line = 0;
  error->code = code;
  dpStrFmt (error->message, sizeof (error->message), "%s", message);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPStatus
dpFail (DPError *error, DPStatus status, const DPChar *fmt, ...)
{
  DPVaList args;
  DP_VA_START (args, fmt);
  dpFailV (error, status, 0, fmt, args);
  DP_VA_END (args);

  return status;
}

DPStatus
dpFailSys (DPError *error, DPStatus status, DPInt code, const DPChar *fmt, ...)
{
  DPVaList args;
  DP_VA_START (args, fmt);
  dpFailV (error, status, code, fmt, args);
  DP_VA_END (args);

  DPChar reason[DP_REASON_MAX];
  dpSysErrorText (code, reason, sizeof (reason));
  DPSize length = dpStrLen (error->message);
  dpStrFmt (error->message + length, sizeof (error->message) - length, ": %s",
            reason);

  return status;
}

DPStatus
dpFailMem (DPError *error)
{
  return dpFail (error, DP_EMEM, "Out of memory");
}

DPVoid
dpLog (const DPLogger *logger, DPLogLevel level, const DPChar *fmt, ...)
{
  if (!logger->handler)
    {
      return;
    }

  DPChar message[DP_ERROR_MAX];
  DPVaList args;
  DP_VA_START (args, fmt);
  dpStrFmtV (message, sizeof (message), fmt, args);
  DP_VA_END (args);

  logger->handler (logger->user, level, message);
}
