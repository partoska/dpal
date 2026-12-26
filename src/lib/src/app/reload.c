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

#include "app/manager.h"
#include "core/spec.h"
#include "plat/common.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* A reload under way. */
typedef struct DPReload
{
  DPManager *manager;
  DPSpec **wanted; /* Processes of the file; NULL once a job has it. */
  DPSize count;
  DPChangeList *changes; /* Has room for every change there can be. */
} DPReload;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - File
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPSpec *
dpReloadFind (const DPReload *reload, const DPChar *name)
{
  for (DPSize i = 0; i < reload->count; ++i)
    {
      if (dpStrEqual (reload->wanted[i]->name, name))
        {
          return reload->wanted[i];
        }
    }

  return NULL;
}

/* Remembers a process of the file. */
static DPStatus
dpReloadCollect (DPVoid *user, const DPSpec *spec)
{
  DPReload *reload = user;
  DPError *error = &reload->manager->error;
  DPStatus status = dpSpecCheck (spec, error);
  if (status != DP_OK)
    {
      return status;
    }

  if (dpReloadFind (reload, spec->name))
    {
      return dpFail (error, DP_EEXIST, "%s: The name is used twice",
                     spec->name);
    }

  DPSpec **wanted
      = dpMemRealloc (reload->wanted, (reload->count + 1) * sizeof (*wanted));
  if (!wanted)
    {
      return dpFailMem (error);
    }

  reload->wanted = wanted;
  wanted[reload->count] = dpSpecDup (spec, spec->name);
  if (!wanted[reload->count])
    {
      return dpFailMem (error);
    }

  ++reload->count;

  return DP_OK;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Changes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpReloadNote (DPReload *reload, DPChangeKind kind, const DPJob *job)
{
  DPChange *change = &reload->changes->items[reload->changes->count++];
  change->kind = kind;
  dpJobInfo (job, &change->info);
}

/* Removes the added processes again. */
static DPVoid
dpReloadUndo (DPReload *reload)
{
  for (DPSize i = 0; i < reload->changes->count; ++i)
    {
      const DPChange *change = &reload->changes->items[i];
      if (change->kind == DP_CHANGE_ADD)
        {
          dpRemove (reload->manager, change->info.id);
        }
    }
}

/* Adds the new processes. This is all that can fail, so it comes first. */
static DPStatus
dpReloadAdd (DPReload *reload)
{
  DPManager *manager = reload->manager;
  for (DPSize i = 0; i < reload->count; ++i)
    {
      const DPSpec *spec = reload->wanted[i];
      if (dpRegistryFind (&manager->registry, spec->name))
        {
          continue;
        }

      DPId id;
      DPStatus status = dpAdd (manager, spec, &id);
      if (status != DP_OK)
        {
          dpReloadUndo (reload);

          return status;
        }

      dpReloadNote (reload, DP_CHANGE_ADD,
                    dpRegistryFindId (&manager->registry, id));
    }

  return DP_OK;
}

/* Finds out what the file changes about a job that is in both. Returns
 * DP_FALSE when it is nothing. */
static DPBool
dpReloadCompare (const DPJob *job, const DPSpec *spec, DPChangeKind *kind)
{
  // One that was about to be removed has been asked to end already.
  DPBool ends
      = dpJobLeaving (job) || !dpSpecSameProgram (dpJobSpec (job), spec);
  *kind = ends && dpJobActive (job) ? DP_CHANGE_RESTART : DP_CHANGE_UPDATE;

  return ends || !dpSpecSameLimits (dpJobSpec (job), spec);
}

static DPVoid
dpReloadUpdate (DPJob *job, DPSpec *spec, DPChangeKind kind)
{
  dpJobUpdate (job, spec);
  dpJobStay (job);
  if (kind == DP_CHANGE_RESTART && dpJobState (job) != DP_STOPPING)
    {
      // A failure is visible in the job, which keeps trying.
      DPError error;
      dpJobRestart (job, &error);
    }
}

static DPVoid
dpReloadUpdateAll (DPReload *reload, DPBool dryRun)
{
  for (DPSize i = 0; i < reload->count; ++i)
    {
      DPSpec *spec = reload->wanted[i];
      DPJob *job = dpRegistryFind (&reload->manager->registry, spec->name);
      DPChangeKind kind;
      if (!dpReloadCompare (job, spec, &kind))
        {
          continue;
        }

      if (!dryRun)
        {
          dpReloadUpdate (job, spec, kind);
          reload->wanted[i] = NULL;
        }

      dpReloadNote (reload, kind, job);
    }
}

static DPVoid
dpReloadRemove (DPReload *reload, DPBool dryRun)
{
  DPRegistry *registry = &reload->manager->registry;
  DPSize i = 0;
  while (i < registry->count)
    {
      DPJob *job = registry->jobs[i];
      if (dpJobLeaving (job) || dpReloadFind (reload, dpJobSpec (job)->name))
        {
          ++i;
          continue;
        }

      if (!dryRun)
        {
          dpJobLeave (job);
        }

      dpReloadNote (reload, DP_CHANGE_REMOVE, job);
      if (dpJobLeaving (job) && dpJobState (job) == DP_STOPPED)
        {
          dpRegistryRemove (registry, job);
        }
      else
        {
          ++i;
        }
    }
}

/* Starts the added processes. */
static DPVoid
dpReloadStart (DPReload *reload)
{
  for (DPSize i = 0; i < reload->changes->count; ++i)
    {
      DPChange *change = &reload->changes->items[i];
      if (change->kind == DP_CHANGE_ADD)
        {
          DPJob *job
              = dpRegistryFindId (&reload->manager->registry, change->info.id);
          DPError error;
          dpJobStart (job, &error);
          dpJobInfo (job, &change->info);
        }
    }
}

static DPStatus
dpReloadApply (DPReload *reload, DPDword flags)
{
  DPManager *manager = reload->manager;
  DPChangeList *changes = reload->changes;
  DPSize most = reload->count + manager->registry.count;
  changes->items = dpMemZalloc (most * sizeof (*changes->items));
  if (!changes->items)
    {
      return dpFailMem (&manager->error);
    }

  DPStatus status = dpReloadAdd (reload);
  if (status != DP_OK)
    {
      dpChangeListFree (changes);

      return status;
    }

  // The updates come last because they hand the processes of the file over.
  DPBool dryRun = (flags & DP_RELOAD_DRY_RUN) != 0;
  dpReloadRemove (reload, dryRun);
  dpReloadUpdateAll (reload, dryRun);
  if (dryRun)
    {
      dpReloadUndo (reload);
    }
  else if (flags & DP_RELOAD_START)
    {
      dpReloadStart (reload);
    }

  return DP_OK;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPStatus
dpReload (DPManager *manager, const DPChar *path, DPDword flags,
          DPChangeList *changes)
{
  changes->items = NULL;
  changes->count = 0;
  if (!dpManagerCanStart (manager))
    {
      return DP_ESTART;
    }

  DPReload reload = { .manager = manager, .changes = changes };
  DPStatus status
      = dpManagerRead (manager, path, DP_FALSE, dpReloadCollect, &reload);
  if (status == DP_OK)
    {
      status = dpReloadApply (&reload, flags);
    }

  for (DPSize i = 0; i < reload.count; ++i)
    {
      dpMemFree (reload.wanted[i]);
    }

  dpMemFree (reload.wanted);

  return status;
}

DPVoid
dpChangeListFree (DPChangeList *changes)
{
  dpMemFree (changes->items);
  changes->items = NULL;
  changes->count = 0;
}
