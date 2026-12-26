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

/* The jobs of a manager, ordered by identifier. */

#ifndef DP_BUS_REGISTRY_H
#define DP_BUS_REGISTRY_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "bus/job.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Jobs; all zeros is an empty registry. */
typedef struct DPRegistry
{
  DPJob **jobs; /**< count jobs by identifier. */
  DPSize count; /**< Number of jobs. */
} DPRegistry;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Destroys all jobs.
 *
 * @param registry Registry to empty.
 */
DPVoid dpRegistryClear (DPRegistry *registry);

/**
 * Adds a job with a free identifier, and with a free name when it has none.
 *
 * @param registry Registry to add to.
 * @param host     Environment of the job.
 * @param spec     What to run; copied.
 * @param job      Receives the job.
 * @param error    Receives the details of a failure.
 * @return DP_OK, DP_EARG, DP_EEXIST or DP_EMEM.
 */
DPStatus dpRegistryAdd (DPRegistry *registry, const DPHost *host,
                        const DPSpec *spec, DPJob **job, DPError *error);

/**
 * Destroys a job.
 *
 * @param registry Registry to remove from.
 * @param job      Job in it.
 */
DPVoid dpRegistryRemove (DPRegistry *registry, DPJob *job);

/**
 * Finds a job by identifier.
 *
 * @param registry Registry to search.
 * @param id       Identifier.
 * @return The job, or NULL.
 */
DPJob *dpRegistryFindId (const DPRegistry *registry, DPId id);

/**
 * Finds a job by name, or by identifier in decimal digits.
 *
 * @param registry Registry to search.
 * @param target   What to find.
 * @return The job, or NULL.
 */
DPJob *dpRegistryFind (const DPRegistry *registry, const DPChar *target);

#endif
