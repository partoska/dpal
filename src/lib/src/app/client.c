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
#include "core/workdir.h"
#include "plat/common.h"
#include "plat/link.h"
#include "plat/system.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* Longest silence of the control process in milliseconds. */
#define DP_REPLY_TIMEOUT (30000)

/* Pause between two looks at a process in milliseconds. */
#define DP_AWAIT_PERIOD (50)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

struct DPClient
{
  DPLink *link;
  DPChar workdir[DP_PATH_MAX];
  DPBuffer message; /* Request, then its reply. */
  DPError error;
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Private
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPStatus
dpClientFail (DPClient *client, DPStatus status, DPInt code)
{
  switch (status)
    {
    case DP_EOFFLINE:
      return dpFail (&client->error, status,
                     "No Daemon Pal control process is running in %s",
                     client->workdir);
    case DP_ETIMEOUT:
      return dpFail (&client->error, status,
                     "The control process in %s does not answer",
                     client->workdir);
    default:
      return dpFailSys (&client->error, status, code,
                        "Cannot talk to the control process in %s",
                        client->workdir);
    }
}

/* Starts a request. */
static DPBuffer *
dpClientBegin (DPClient *client, DPCommand command)
{
  dpBufferFree (&client->message);
  dpWireBegin (&client->message);
  dpWirePutNum (&client->message, DP_WIRE_VERSION);
  dpWirePutNum (&client->message, (DPDword)command);

  return &client->message;
}

/* Replaces the request by the body of its reply. */
static DPStatus
dpClientExchange (DPClient *client, DPInt *code)
{
  DPBuffer *message = &client->message;
  DPStatus status = dpLinkSend (client->link, message->data, message->size,
                                DP_REPLY_TIMEOUT, code);
  if (status != DP_OK)
    {
      return status;
    }

  DPChar head[DP_WIRE_HEAD];
  status
      = dpLinkRecv (client->link, head, sizeof (head), DP_REPLY_TIMEOUT, code);
  if (status != DP_OK)
    {
      return status;
    }

  DPReader in = { head, sizeof (head) };
  DPDword size = dpWireGetNum (&in);
  DPChar *data
      = size <= DP_WIRE_MAX ? dpMemRealloc (message->data, size) : NULL;
  if (!data)
    {
      *code = dpSysOutOfMemory ();

      return DP_ESYS;
    }

  message->data = data;
  message->capacity = size;
  message->size = size;

  return dpLinkRecv (client->link, data, size, DP_REPLY_TIMEOUT, code);
}

/* Sends the request and returns what the manager says. On success the
 * reader is at the processes of the reply. */
static DPStatus
dpClientCall (DPClient *client, DPReader *in)
{
  if (!client->link)
    {
      return dpClientFail (client, DP_EOFFLINE, 0);
    }

  dpWireEnd (&client->message, 0);
  if (client->message.failed)
    {
      return dpFailMem (&client->error);
    }

  DPInt code = 0;
  DPStatus status = dpClientExchange (client, &code);
  if (status != DP_OK)
    {
      // A late reply would be taken for that of the next request.
      dpLinkClose (client->link);
      client->link = NULL;

      return dpClientFail (client, status, code);
    }

  in->data = client->message.data;
  in->size = client->message.size;
  if (dpWireGetNum (in) != DP_WIRE_VERSION)
    {
      return dpFail (&client->error, DP_EPROTO,
                     "The control process in %s is of another version",
                     client->workdir);
    }

  status = (DPStatus)(DPInt)dpWireGetNum (in);
  if (status != DP_OK)
    {
      DPDword line = dpWireGetNum (in);
      DPInt failure = (DPInt)dpWireGetNum (in);
      dpFail (&client->error, status, "%s", dpWireGetStr (in));
      client->error.line = line;
      client->error.code = failure;
    }

  return status;
}

/* Sends the request and gets the one process it concerns. */
static DPStatus
dpClientCallInfo (DPClient *client, DPInfo *info)
{
  DPReader in;
  DPStatus status = dpClientCall (client, &in);
  if (status == DP_OK && info)
    {
      dpWireGetNum (&in);
      dpWireGetInfo (&in, info);
    }

  return status;
}

/* Refuses an empty target, which means all processes in a request. */
static DPStatus
dpClientMissing (DPClient *client, const DPChar *target)
{
  return dpFail (&client->error, DP_EMISSING, "Process not found: \"%s\"",
                 target);
}

static DPStatus
dpClientTarget (DPClient *client, DPCommand command, const DPChar *target,
                DPInfo *info)
{
  if (target[0] == '\0')
    {
      return dpClientMissing (client, target);
    }

  dpWirePutStr (dpClientBegin (client, command), target);

  return dpClientCallInfo (client, info);
}

/* Starts a request with a path, which the manager would look for elsewhere
 * if it was relative. */
static DPStatus
dpClientBeginPath (DPClient *client, DPCommand command, const DPChar *path)
{
  DPChar absolute[DP_PATH_MAX] = "";
  if (path && !dpPathJoin (NULL, path, absolute, sizeof (absolute)))
    {
      return dpFail (&client->error, DP_EARG, "Path is too long: %s", path);
    }

  dpWirePutStr (dpClientBegin (client, command), absolute);

  return DP_OK;
}

static DPStatus
dpClientPath (DPClient *client, DPCommand command, const DPChar *path)
{
  DPStatus status = dpClientBeginPath (client, command, path);

  return status == DP_OK ? dpClientCallInfo (client, NULL) : status;
}

/* Reads how many items a reply has, but no more than fit in: every one takes
 * at least the bytes of its size. */
static DPSize
dpClientCount (DPReader *in)
{
  DPSize count = dpWireGetNum (in);
  DPSize most = in->size / DP_WIRE_HEAD;

  return count < most ? count : most;
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPClient *
dpClientInit (DPVoid)
{
  return dpMemZalloc (sizeof (DPClient));
}

DPVoid
dpClientDestroy (DPClient *client)
{
  if (!client)
    {
      return;
    }

  dpLinkClose (client->link);
  dpBufferFree (&client->message);
  dpMemFree (client);
}

const DPError *
dpClientError (const DPClient *client)
{
  return &client->error;
}

DPStatus
dpClientOpen (DPClient *client, const DPChar *workdir)
{
  dpLinkClose (client->link);
  client->link = NULL;

  DPStatus status = dpWorkdirFind (workdir, client->workdir, &client->error);
  if (status != DP_OK)
    {
      return status;
    }

  DPInt code = 0;
  status = dpLinkOpen (&client->link, client->workdir, &code);

  return status == DP_OK ? DP_OK : dpClientFail (client, status, code);
}

DPStatus
dpClientList (DPClient *client, const DPChar *target, DPInfoList *list)
{
  list->items = NULL;
  list->count = 0;
  if (target && target[0] == '\0')
    {
      return dpClientMissing (client, target);
    }

  dpWirePutStr (dpClientBegin (client, DP_CMD_LIST), target);

  DPReader in;
  DPStatus status = dpClientCall (client, &in);
  if (status != DP_OK)
    {
      return status;
    }

  DPSize count = dpClientCount (&in);
  list->items = dpMemZalloc (count * sizeof (*list->items));
  if (!list->items)
    {
      return dpFailMem (&client->error);
    }

  for (; list->count < count; ++list->count)
    {
      dpWireGetInfo (&in, &list->items[list->count]);
    }

  return DP_OK;
}

DPVoid
dpInfoListFree (DPInfoList *list)
{
  dpMemFree (list->items);
  list->items = NULL;
  list->count = 0;
}

DPStatus
dpClientAdd (DPClient *client, const DPSpec *spec, DPInfo *info)
{
  dpWirePutSpec (dpClientBegin (client, DP_CMD_ADD), spec);

  return dpClientCallInfo (client, info);
}

DPStatus
dpClientRemove (DPClient *client, const DPChar *target, DPInfo *info)
{
  return dpClientTarget (client, DP_CMD_REMOVE, target, info);
}

DPStatus
dpClientStart (DPClient *client, const DPChar *target, DPInfo *info)
{
  return dpClientTarget (client, DP_CMD_START, target, info);
}

DPStatus
dpClientStop (DPClient *client, const DPChar *target, DPInfo *info)
{
  return dpClientTarget (client, DP_CMD_STOP, target, info);
}

DPStatus
dpClientRestart (DPClient *client, const DPChar *target, DPInfo *info)
{
  return dpClientTarget (client, DP_CMD_RESTART, target, info);
}

static const DPChar *
dpClientStateText (DPState state)
{
  switch (state)
    {
    case DP_RUNNING:
      return "running";
    case DP_STOPPING:
    case DP_REMOVING:
      return "stopping";
    default:
      return "not running";
    }
}

DPStatus
dpClientAwait (DPClient *client, const DPChar *target, DPState state,
               DPDword timeout, DPInfo *info)
{
  DPQword deadline = dpTimeNow () + timeout;
  DPInfo current;
  for (;;)
    {
      DPStatus status = dpClientTarget (client, DP_CMD_LIST, target, &current);
      if (status != DP_OK)
        {
          return status;
        }

      if (info)
        {
          *info = current;
        }

      if (current.state == state)
        {
          return DP_OK;
        }

      if (state == DP_RUNNING && current.state == DP_WAITING
          && current.exit == DP_EXIT_START)
        {
          return dpFail (&client->error, DP_ESTART, "%s: %s", current.name,
                         current.reason);
        }

      if (dpTimeNow () >= deadline)
        {
          return dpFail (&client->error, DP_ETIMEOUT,
                         "%s: Still %s after %u ms", current.name,
                         dpClientStateText (current.state), timeout);
        }

      dpTimeSleep (DP_AWAIT_PERIOD);
    }
}

DPStatus
dpClientLoad (DPClient *client, const DPChar *path)
{
  return dpClientPath (client, DP_CMD_LOAD, path);
}

DPStatus
dpClientReload (DPClient *client, const DPChar *path, DPDword flags,
                DPChangeList *changes)
{
  changes->items = NULL;
  changes->count = 0;
  DPStatus status = dpClientBeginPath (client, DP_CMD_RELOAD, path);
  if (status != DP_OK)
    {
      return status;
    }

  dpWirePutNum (&client->message, flags);

  DPReader in;
  status = dpClientCall (client, &in);
  if (status != DP_OK)
    {
      return status;
    }

  DPSize count = dpClientCount (&in);
  changes->items = dpMemZalloc (count * sizeof (*changes->items));
  if (!changes->items)
    {
      return dpFailMem (&client->error);
    }

  for (; changes->count < count; ++changes->count)
    {
      dpWireGetChange (&in, &changes->items[changes->count]);
    }

  return DP_OK;
}

DPStatus
dpClientSave (DPClient *client, const DPChar *path)
{
  return dpClientPath (client, DP_CMD_SAVE, path);
}

DPStatus
dpClientShutdown (DPClient *client, DPDword timeout)
{
  dpClientBegin (client, DP_CMD_SHUTDOWN);
  DPStatus status = dpClientCallInfo (client, NULL);
  if (status != DP_OK || timeout == 0)
    {
      return status;
    }

  // The connection lasts as long as the manager.
  DPChar byte;
  DPInt code = 0;
  status = dpLinkRecv (client->link, &byte, sizeof (byte), timeout, &code);
  if (status == DP_ETIMEOUT)
    {
      return dpFail (&client->error, status,
                     "The control process is still shutting down after %u ms",
                     timeout);
    }

  dpLinkClose (client->link);
  client->link = NULL;

  return DP_OK;
}
