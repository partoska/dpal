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

#include "core/buffer.h"
#include "plat/common.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpBufferAdd (DPBuffer *buffer, const DPVoid *data, DPSize size)
{
  if (buffer->failed)
    {
      return;
    }

  if (size > buffer->capacity - buffer->size)
    {
      DPSize capacity = (buffer->size + size) * 2;
      DPChar *grown = dpMemRealloc (buffer->data, capacity);
      if (!grown)
        {
          dpBufferFree (buffer);
          buffer->failed = DP_TRUE;

          return;
        }

      buffer->data = grown;
      buffer->capacity = capacity;
    }

  dpMemMove (buffer->data + buffer->size, data, size);
  buffer->size += size;
}

DPVoid
dpBufferAddAll (DPBuffer *buffer, ...)
{
  DPVaList args;
  DP_VA_START (args, buffer);
  const DPChar *str;
  while ((str = DP_VA_ARG (args, const DPChar *)))
    {
      dpBufferAdd (buffer, str, dpStrLen (str));
    }

  DP_VA_END (args);
}

DPVoid
dpBufferAddNum (DPBuffer *buffer, DPQword number)
{
  DPChar digits[32];
  dpStrFmt (digits, sizeof (digits), "%llu", number);
  dpBufferAdd (buffer, digits, dpStrLen (digits));
}

DPVoid
dpBufferDrop (DPBuffer *buffer, DPSize size)
{
  buffer->size -= size;
  dpMemMove (buffer->data, buffer->data + size, buffer->size);
}

DPVoid
dpBufferFree (DPBuffer *buffer)
{
  dpMemFree (buffer->data);
  buffer->data = NULL;
  buffer->size = 0;
  buffer->capacity = 0;
  buffer->failed = DP_FALSE;
}
