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

/* A supervised process: started, watched, stopped and started again. */

#ifndef DP_BUS_JOB_H
#define DP_BUS_JOB_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "core/error.h"
#include "plat/loop.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Time that never comes. */
#define DP_NEVER (~0ULL)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** What jobs need from their manager; outlives them. */
typedef struct DPHost
{
  DPLoop *loop;                /**< Loop to run children in. */
  DPChar workdir[DP_PATH_MAX]; /**< Working directory. */
  DPLogger logger;             /**< Where messages go. */
} DPHost;

/** Opaque job, from dpJobInit(); released by dpJobDestroy(). */
typedef struct DPJob DPJob;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Allocates a stopped job.
 *
 * @param host Environment of the job.
 * @param spec Copy made by dpSpecDup(), which the job takes over.
 * @return New job, or NULL when out of memory; spec is then released.
 */
DPJob *dpJobInit (const DPHost *host, DPSpec *spec);

/**
 * Releases a job. Its process is left behind when it runs.
 *
 * @param job Job to destroy.
 */
DPVoid dpJobDestroy (DPJob *job);

/**
 * Gets what a job runs.
 *
 * @param job Job to inspect.
 */
const DPSpec *dpJobSpec (const DPJob *job);

/**
 * Gets what a job is doing.
 *
 * @param job Job to inspect.
 */
DPState dpJobState (const DPJob *job);

/**
 * Takes a snapshot of a job.
 *
 * @param job  Job to inspect.
 * @param info Receives the snapshot.
 */
DPVoid dpJobInfo (const DPJob *job, DPInfo *info);

/**
 * Starts a job; see dpStart().
 *
 * @param job   Job to start.
 * @param error Receives the details of a failure.
 * @return DP_OK, or DP_ESTART.
 */
DPStatus dpJobStart (DPJob *job, DPError *error);

/**
 * Stops a job; see dpStop().
 *
 * @param job Job to stop.
 */
DPVoid dpJobStop (DPJob *job);

/**
 * Restarts a job; see dpRestart().
 *
 * @param job   Job to restart.
 * @param error Receives the details of a failure.
 * @return DP_OK, or DP_ESTART.
 */
DPStatus dpJobRestart (DPJob *job, DPError *error);

/**
 * Replaces what a job runs. Limits and delays apply at once, the rest with the
 * next start.
 *
 * @param job  Job to change; it keeps its identifier.
 * @param spec Copy made by dpSpecDup() with the name of the job, which the job
 *             takes over.
 */
DPVoid dpJobUpdate (DPJob *job, DPSpec *spec);

/**
 * Stops a job for good: once it is in DP_STOPPED, it is to be destroyed.
 *
 * @param job Job to stop. When it is stopping already, it is left alone.
 */
DPVoid dpJobLeave (DPJob *job);

/**
 * Takes back dpJobLeave(). A job that ran before starts again once it has
 * ended.
 *
 * @param job Leaving job.
 */
DPVoid dpJobStay (DPJob *job);

/**
 * Tells whether dpJobLeave() was called.
 *
 * @param job Job to inspect.
 */
DPBool dpJobLeaving (const DPJob *job);

/**
 * Tells whether a job is meant to run: it does, waits for its next start, or
 * starts again once it has ended. A leaving job counts as if it stayed.
 *
 * @param job Job to inspect.
 */
DPBool dpJobActive (const DPJob *job);

/**
 * Does what is due: notices that the process has ended, starts it again, or
 * kills it when it takes too long to stop.
 *
 * @param job Job to look after.
 */
DPVoid dpJobTick (DPJob *job);

/**
 * Tells when dpJobTick() has something to do, unless the process ends
 * before.
 *
 * @param job Job to inspect.
 * @return Time on the clock of dpTimeNow(), or DP_NEVER.
 */
DPQword dpJobDue (const DPJob *job);

#endif
