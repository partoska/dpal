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

/* Checking and copying process specifications. */

#ifndef DP_CORE_SPEC_H
#define DP_CORE_SPEC_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dpal.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_LOG_ROTATION_MAX (255)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Tells whether a string can be the name of a process. Such a name is safe
 * as a part of a file name.
 *
 * @param name NUL-terminated string.
 * @return DP_TRUE for a letter followed by letters, digits, _ and -, shorter
 *         than DP_NAME_MAX.
 */
DPBool dpNameValid (const DPChar *name);

/**
 * Makes a name out of the path of an executable, e.g. "web_sh" for
 * "/srv/web.sh".
 *
 * @param app Path of the executable.
 * @param out Receives a valid name; DP_NAME_MAX bytes.
 */
DPVoid dpNameDerive (const DPChar *app, DPChar *out);

/**
 * Checks that a specification is complete and valid. Its name may be NULL.
 *
 * @param spec  Specification to check.
 * @param error Receives the details of a failure.
 * @return DP_OK, or DP_EARG.
 */
DPStatus dpSpecCheck (const DPSpec *spec, DPError *error);

/**
 * Copies a specification with everything it points to.
 *
 * @param spec Valid specification.
 * @param name Name of the copy.
 * @return New specification, or NULL when out of memory; release it with
 *         dpMemFree().
 */
DPSpec *dpSpecDup (const DPSpec *spec, const DPChar *name);

/**
 * Tells whether two specifications run the same program in the same way: with
 * equal app, dir, args and envs.
 *
 * @param a First valid specification.
 * @param b Second valid specification.
 */
DPBool dpSpecSameProgram (const DPSpec *a, const DPSpec *b);

/**
 * Tells whether two specifications have equal limits and delays, which can
 * change while the program runs.
 *
 * @param a First specification.
 * @param b Second specification.
 */
DPBool dpSpecSameLimits (const DPSpec *a, const DPSpec *b);

#endif
