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

/* Recording failures, and messages about the work of a manager. */

#ifndef DP_CORE_ERROR_H
#define DP_CORE_ERROR_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dpal.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Where messages go. */
typedef struct DPLogger
{
  DPLogFn handler; /**< Function to call, or NULL to drop them. */
  DPVoid *user;    /**< Passed to handler. */
} DPLogger;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Records a failure.
 *
 * @param error  Record to fill.
 * @param status What failed.
 * @param fmt    printf()-style message.
 * @param ...    Arguments of fmt.
 * @return status, for returning it at once.
 */
DPStatus dpFail (DPError *error, DPStatus status, const DPChar *fmt, ...)
    DP_PRINTF (3, 4);

/**
 * Records a failure with a system error code, whose description is appended
 * to the message.
 *
 * @param error  Record to fill.
 * @param status What failed.
 * @param code   System error code.
 * @param fmt    printf()-style message.
 * @param ...    Arguments of fmt.
 * @return status, for returning it at once.
 */
DPStatus dpFailSys (DPError *error, DPStatus status, DPInt code,
                    const DPChar *fmt, ...) DP_PRINTF (4, 5);

/**
 * Records that memory ran out.
 *
 * @param error Record to fill.
 * @return DP_EMEM, for returning it at once.
 */
DPStatus dpFailMem (DPError *error);

/**
 * Passes on a message.
 *
 * @param logger Where to.
 * @param level  Severity of the message.
 * @param fmt    printf()-style message without newline.
 * @param ...    Arguments of fmt.
 */
DPVoid dpLog (const DPLogger *logger, DPLogLevel level, const DPChar *fmt, ...)
    DP_PRINTF (3, 4);

#endif
