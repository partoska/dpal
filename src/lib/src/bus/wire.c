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

#include "bus/wire.h"
#include "plat/common.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Writing
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpWireEncode (DPChar *bytes, DPDword number)
{
  for (DPInt i = 0; i < 4; ++i)
    {
      bytes[i] = (DPChar)(DPByte)(number >> (8 * i));
    }
}

DPSize
dpWireBegin (DPBuffer *out)
{
  DPSize start = out->size;
  dpWirePutNum (out, 0);

  return start;
}

DPVoid
dpWireEnd (DPBuffer *out, DPSize start)
{
  if (!out->failed)
    {
      dpWireEncode (out->data + start,
                    (DPDword)(out->size - start - DP_WIRE_HEAD));
    }
}

DPVoid
dpWirePutNum (DPBuffer *out, DPDword number)
{
  DPChar bytes[4];
  dpWireEncode (bytes, number);
  dpBufferAdd (out, bytes, sizeof (bytes));
}

DPVoid
dpWirePutBig (DPBuffer *out, DPQword number)
{
  dpWirePutNum (out, (DPDword)number);
  dpWirePutNum (out, (DPDword)(number >> 32));
}

DPVoid
dpWirePutStr (DPBuffer *out, const DPChar *str)
{
  // The terminating NUL is sent along, so the reader needs no copy.
  DPSize size = str ? dpStrLen (str) + 1 : 0;
  dpWirePutNum (out, (DPDword)size);
  dpBufferAdd (out, str, size);
}

static DPVoid
dpWirePutList (DPBuffer *out, const DPChar *const *list)
{
  DPDword count = 0;
  while (list && list[count])
    {
      ++count;
    }

  dpWirePutNum (out, count);
  for (DPDword i = 0; i < count; ++i)
    {
      dpWirePutStr (out, list[i]);
    }
}

DPVoid
dpWirePutSpec (DPBuffer *out, const DPSpec *spec)
{
  DPSize start = dpWireBegin (out);
  dpWirePutNum (out, (DPDword)spec->id);
  dpWirePutStr (out, spec->name);
  dpWirePutStr (out, spec->app);
  dpWirePutStr (out, spec->dir);
  dpWirePutList (out, spec->args);
  dpWirePutList (out, spec->envs);
  dpWirePutBig (out, spec->maxMemory);
  dpWirePutBig (out, spec->logMaxSize);
  dpWirePutNum (out, spec->logRotation);
  dpWirePutNum (out, spec->restartSec);
  dpWirePutNum (out, spec->stopSec);
  dpWireEnd (out, start);
}

DPVoid
dpWirePutInfo (DPBuffer *out, const DPInfo *info)
{
  DPSize start = dpWireBegin (out);
  dpWirePutNum (out, (DPDword)info->id);
  dpWirePutStr (out, info->name);
  dpWirePutNum (out, (DPDword)info->state);
  dpWirePutNum (out, (DPDword)info->pid);
  dpWirePutNum (out, info->restarts);
  dpWirePutBig (out, info->uptime);
  dpWirePutNum (out, (DPDword)info->exit);
  dpWirePutNum (out, (DPDword)info->code);
  dpWirePutStr (out, info->reason);
  dpWireEnd (out, start);
}

DPVoid
dpWirePutChange (DPBuffer *out, const DPChange *change)
{
  DPSize start = dpWireBegin (out);
  dpWirePutNum (out, (DPDword)change->kind);
  dpWirePutInfo (out, &change->info);
  dpWireEnd (out, start);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Reading
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Takes bytes off the message, or all that is left when it has fewer. */
static DPReader
dpWireTake (DPReader *in, DPSize size)
{
  DPReader part = { in->data, size < in->size ? size : in->size };
  in->data += part.size;
  in->size -= part.size;

  return part;
}

DPDword
dpWireGetNum (DPReader *in)
{
  DPReader part = dpWireTake (in, 4);
  DPDword number = 0;
  for (DPSize i = 0; i < part.size; ++i)
    {
      number |= (DPDword)(DPByte)part.data[i] << (8 * i);
    }

  return number;
}

DPQword
dpWireGetBig (DPReader *in)
{
  DPQword low = dpWireGetNum (in);

  return low | (DPQword)dpWireGetNum (in) << 32;
}

const DPChar *
dpWireGetStr (DPReader *in)
{
  DPReader part = dpWireTake (in, dpWireGetNum (in));

  return part.size > 0 && part.data[part.size - 1] == '\0' ? part.data : "";
}

/* Reads a list into slots and returns the ones left. */
static const DPChar **
dpWireGetList (DPReader *in, const DPChar **slots)
{
  DPDword count = dpWireGetNum (in);
  for (DPDword i = 0; i < count && in->size > 0; ++i)
    {
      *slots++ = dpWireGetStr (in);
    }

  *slots++ = NULL;

  return slots;
}

DPVoid *
dpWireGetSpec (DPReader *in, DPSpec *spec)
{
  DPReader part = dpWireTake (in, dpWireGetNum (in));

  // Every string takes at least the 4 bytes of its size.
  const DPChar **slots
      = dpMemZalloc ((part.size / 4 + 2) * sizeof (const DPChar *));
  if (!slots)
    {
      return NULL;
    }

  spec->id = (DPId)dpWireGetNum (&part);
  spec->name = dpWireGetStr (&part);
  spec->name = spec->name[0] != '\0' ? spec->name : NULL;
  spec->app = dpWireGetStr (&part);
  spec->dir = dpWireGetStr (&part);
  const DPChar **rest = dpWireGetList (&part, slots);
  dpWireGetList (&part, rest);
  spec->args = slots;
  spec->envs = rest;
  spec->maxMemory = dpWireGetBig (&part);
  spec->logMaxSize = dpWireGetBig (&part);
  spec->logRotation = dpWireGetNum (&part);
  spec->restartSec = dpWireGetNum (&part);
  spec->stopSec = dpWireGetNum (&part);

  return slots;
}

DPVoid
dpWireGetInfo (DPReader *in, DPInfo *info)
{
  DPReader part = dpWireTake (in, dpWireGetNum (in));
  info->id = (DPId)dpWireGetNum (&part);
  dpStrFmt (info->name, sizeof (info->name), "%s", dpWireGetStr (&part));
  info->state = (DPState)dpWireGetNum (&part);
  info->pid = (DPInt)dpWireGetNum (&part);
  info->restarts = dpWireGetNum (&part);
  info->uptime = dpWireGetBig (&part);
  info->exit = (DPExit)dpWireGetNum (&part);
  info->code = (DPInt)dpWireGetNum (&part);
  dpStrFmt (info->reason, sizeof (info->reason), "%s", dpWireGetStr (&part));
}

DPVoid
dpWireGetChange (DPReader *in, DPChange *change)
{
  DPReader part = dpWireTake (in, dpWireGetNum (in));
  change->kind = (DPChangeKind)dpWireGetNum (&part);
  dpWireGetInfo (&part, &change->info);
}
