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

#include "bus/registry.h"
#include "core/spec.h"
#include "plat/common.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_ID_MAX (0x7fffffff)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Finds the position of the first job whose identifier is not lower. */
static DPSize
dpRegistrySeek (const DPRegistry *registry, DPId id)
{
  DPSize low = 0;
  DPSize high = registry->count;
  while (low < high)
    {
      DPSize middle = low + (high - low) / 2;
      if (dpJobSpec (registry->jobs[middle])->id < id)
        {
          low = middle + 1;
        }
      else
        {
          high = middle;
        }
    }

  return low;
}

/* Chooses the lowest free identifier from the wanted one on, or one above
 * all others. Returns DP_FALSE when there is none. */
static DPBool
dpRegistryFreeId (const DPRegistry *registry, DPId wanted, DPId *id)
{
  DPSize next = 0;
  if (wanted == DP_ID_ANY)
    {
      next = registry->count;
      wanted = next > 0 ? dpJobSpec (registry->jobs[next - 1])->id : 0;
      if (wanted == DP_ID_MAX)
        {
          return DP_FALSE;
        }

      *id = wanted + 1;

      return DP_TRUE;
    }

  for (next = dpRegistrySeek (registry, wanted);
       next < registry->count
       && dpJobSpec (registry->jobs[next])->id == wanted;
       ++next)
    {
      if (wanted == DP_ID_MAX)
        {
          return DP_FALSE;
        }

      ++wanted;
    }

  *id = wanted;

  return DP_TRUE;
}

static DPJob *
dpRegistryFindName (const DPRegistry *registry, const DPChar *name)
{
  for (DPSize i = 0; i < registry->count; ++i)
    {
      if (dpStrEqual (dpJobSpec (registry->jobs[i])->name, name))
        {
          return registry->jobs[i];
        }
    }

  return NULL;
}

/* Names a job after its executable, with a number when that is taken. */
static DPVoid
dpRegistryFreeName (const DPRegistry *registry, const DPChar *app,
                    DPChar *name)
{
  DPChar base[DP_NAME_MAX];
  dpNameDerive (app, base);
  dpStrFmt (name, DP_NAME_MAX, "%s", base);

  for (DPDword i = 1; dpRegistryFindName (registry, name); ++i)
    {
      DPChar suffix[16];
      dpStrFmt (suffix, sizeof (suffix), "-%u", i);
      DPInt room = (DPInt)(DP_NAME_MAX - 1 - dpStrLen (suffix));
      dpStrFmt (name, DP_NAME_MAX, "%.*s%s", room, base, suffix);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpRegistryClear (DPRegistry *registry)
{
  for (DPSize i = 0; i < registry->count; ++i)
    {
      dpJobDestroy (registry->jobs[i]);
    }

  dpMemFree (registry->jobs);
  registry->jobs = NULL;
  registry->count = 0;
}

DPStatus
dpRegistryAdd (DPRegistry *registry, const DPHost *host, const DPSpec *spec,
               DPJob **job, DPError *error)
{
  DPStatus status = dpSpecCheck (spec, error);
  if (status != DP_OK)
    {
      return status;
    }

  DPChar name[DP_NAME_MAX];
  if (!spec->name)
    {
      dpRegistryFreeName (registry, spec->app, name);
    }
  else if (dpRegistryFindName (registry, spec->name))
    {
      return dpFail (error, DP_EEXIST, "%s: The name is taken", spec->name);
    }
  else
    {
      dpStrFmt (name, sizeof (name), "%s", spec->name);
    }

  DPId id;
  if (!dpRegistryFreeId (registry, spec->id, &id))
    {
      return dpFail (error, DP_EARG, "%s: No identifier is left", name);
    }

  DPJob **jobs
      = dpMemRealloc (registry->jobs, (registry->count + 1) * sizeof (*jobs));
  if (!jobs)
    {
      return dpFailMem (error);
    }

  registry->jobs = jobs;

  DPSpec *copy = dpSpecDup (spec, name);
  if (!copy)
    {
      return dpFailMem (error);
    }

  copy->id = id;
  *job = dpJobInit (host, copy);
  if (!*job)
    {
      return dpFailMem (error);
    }

  DPSize position = dpRegistrySeek (registry, id);
  dpMemMove (jobs + position + 1, jobs + position,
             (registry->count - position) * sizeof (*jobs));
  jobs[position] = *job;
  ++registry->count;

  return DP_OK;
}

DPVoid
dpRegistryRemove (DPRegistry *registry, DPJob *job)
{
  DPSize position = dpRegistrySeek (registry, dpJobSpec (job)->id);
  --registry->count;
  dpMemMove (registry->jobs + position, registry->jobs + position + 1,
             (registry->count - position) * sizeof (*registry->jobs));
  dpJobDestroy (job);
}

DPJob *
dpRegistryFindId (const DPRegistry *registry, DPId id)
{
  DPSize position = dpRegistrySeek (registry, id);

  return position < registry->count
                 && dpJobSpec (registry->jobs[position])->id == id
             ? registry->jobs[position]
             : NULL;
}

DPJob *
dpRegistryFind (const DPRegistry *registry, const DPChar *target)
{
  // Names start with a letter, so they cannot be mistaken for a number.
  if (target[0] < '0' || target[0] > '9')
    {
      return dpRegistryFindName (registry, target);
    }

  const DPChar *end;
  DPQword id = dpStrToNum (target, &end);

  return *end == '\0' && id <= DP_ID_MAX
             ? dpRegistryFindId (registry, (DPId)id)
             : NULL;
}
