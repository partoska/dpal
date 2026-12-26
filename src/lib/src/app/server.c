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
#include "bus/wire.h"
#include "plat/common.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* A connected client. */
typedef struct DPPeer
{
  DPServer *server;
  struct DPPeer *next;
  DPStream *stream;
  DPBuffer input; /* What has arrived of the next request. */
} DPPeer;

struct DPServer
{
  DPManager *manager;
  DPPeer *peers;
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Commands
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/* The functions below execute a command and append the processes it
 * concerns, preceded by their number, on success. */

static DPVoid
dpReplyInfo (DPBuffer *out, const DPInfo *info)
{
  dpWirePutNum (out, 1);
  dpWirePutInfo (out, info);
}

static DPStatus
dpReplyList (DPManager *manager, DPReader *in, DPBuffer *out)
{
  DPInfo info;
  const DPChar *target = dpWireGetStr (in);
  if (target[0] != '\0')
    {
      DPStatus status = dpFind (manager, target, &info);
      if (status == DP_OK)
        {
          dpReplyInfo (out, &info);
        }

      return status;
    }

  dpWirePutNum (out, (DPDword)dpCount (manager));
  for (DPSize i = 0; dpAt (manager, i, &info); ++i)
    {
      dpWirePutInfo (out, &info);
    }

  return DP_OK;
}

static DPStatus
dpReplyAdd (DPManager *manager, DPReader *in, DPBuffer *out)
{
  DPSpec spec;
  DPVoid *memory = dpWireGetSpec (in, &spec);
  if (!memory)
    {
      return dpFailMem (&manager->error);
    }

  DPId id;
  DPStatus status = dpAdd (manager, &spec, &id);
  dpMemFree (memory);
  if (status == DP_OK)
    {
      DPInfo info;
      dpJobInfo (dpRegistryFindId (&manager->registry, id), &info);
      dpReplyInfo (out, &info);
    }

  return status;
}

static DPStatus
dpReplyRemove (DPManager *manager, DPReader *in, DPBuffer *out)
{
  DPInfo info;
  DPStatus status = dpFind (manager, dpWireGetStr (in), &info);
  if (status == DP_OK)
    {
      status = dpRemove (manager, info.id);
    }

  if (status == DP_OK)
    {
      dpReplyInfo (out, &info);
    }

  return status;
}

/* Starts, stops or restarts a process. */
static DPStatus
dpReplyChange (DPManager *manager, DPReader *in, DPBuffer *out,
               DPStatus (*change) (DPManager *, DPId))
{
  DPInfo info;
  DPStatus status = dpFind (manager, dpWireGetStr (in), &info);
  if (status == DP_OK)
    {
      status = change (manager, info.id);
    }

  if (status == DP_OK)
    {
      dpJobInfo (dpRegistryFindId (&manager->registry, info.id), &info);
      dpReplyInfo (out, &info);
    }

  return status;
}

static DPStatus
dpReplyLoad (DPManager *manager, DPReader *in, DPBuffer *out)
{
  dpWirePutNum (out, 0);

  return dpLoad (manager, dpWireGetStr (in));
}

static DPStatus
dpReplyReload (DPManager *manager, DPReader *in, DPBuffer *out)
{
  const DPChar *path = dpWireGetStr (in);
  DPDword flags = dpWireGetNum (in);
  DPChangeList changes;
  DPStatus status
      = dpReload (manager, path[0] != '\0' ? path : NULL, flags, &changes);

  dpWirePutNum (out, (DPDword)changes.count);
  for (DPSize i = 0; i < changes.count; ++i)
    {
      dpWirePutChange (out, &changes.items[i]);
    }

  dpChangeListFree (&changes);

  return status;
}

static DPStatus
dpReplySave (DPManager *manager, DPReader *in, DPBuffer *out)
{
  const DPChar *path = dpWireGetStr (in);
  dpWirePutNum (out, 0);

  return dpSave (manager, path[0] != '\0' ? path : NULL);
}

static DPStatus
dpReplyShutdown (DPManager *manager, DPBuffer *out)
{
  dpWirePutNum (out, 0);
  dpShutdown (manager);

  return DP_OK;
}

static DPStatus
dpExecute (DPManager *manager, DPReader *in, DPBuffer *out)
{
  if (dpWireGetNum (in) != DP_WIRE_VERSION)
    {
      return dpFail (&manager->error, DP_EPROTO,
                     "The control process is Daemon Pal %s and does not "
                     "understand this client",
                     DP_VERSION);
    }

  DPDword command = dpWireGetNum (in);
  switch (command)
    {
    case DP_CMD_LIST:
      return dpReplyList (manager, in, out);
    case DP_CMD_ADD:
      return dpReplyAdd (manager, in, out);
    case DP_CMD_REMOVE:
      return dpReplyRemove (manager, in, out);
    case DP_CMD_START:
      return dpReplyChange (manager, in, out, dpStart);
    case DP_CMD_STOP:
      return dpReplyChange (manager, in, out, dpStop);
    case DP_CMD_RESTART:
      return dpReplyChange (manager, in, out, dpRestart);
    case DP_CMD_LOAD:
      return dpReplyLoad (manager, in, out);
    case DP_CMD_SAVE:
      return dpReplySave (manager, in, out);
    case DP_CMD_RELOAD:
      return dpReplyReload (manager, in, out);
    case DP_CMD_SHUTDOWN:
      return dpReplyShutdown (manager, out);
    default:
      return dpFail (&manager->error, DP_EPROTO,
                     "The control process is Daemon Pal %s and does not know "
                     "command %u",
                     DP_VERSION, command);
    }
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Clients
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

static DPVoid
dpPeerDestroy (DPPeer *peer)
{
  DPPeer **link = &peer->server->peers;
  while (*link != peer)
    {
      link = &(*link)->next;
    }

  *link = peer->next;
  dpStreamClose (peer->stream);
  dpBufferFree (&peer->input);
  dpMemFree (peer);
}

static DPVoid
dpPeerAnswer (DPPeer *peer, DPReader request)
{
  DPManager *manager = peer->server->manager;

  // Failures of a client are not those of the program that runs the manager.
  DPError kept = manager->error;
  DPBuffer body = { 0 };
  DPStatus status = dpExecute (manager, &request, &body);
  DPError failure = manager->error;
  manager->error = kept;

  DPBuffer reply = { 0 };
  DPSize start = dpWireBegin (&reply);
  dpWirePutNum (&reply, DP_WIRE_VERSION);
  dpWirePutNum (&reply, (DPDword)status);
  if (status == DP_OK)
    {
      dpBufferAdd (&reply, body.data, body.size);
    }
  else
    {
      dpWirePutNum (&reply, (DPDword)failure.line);
      dpWirePutNum (&reply, (DPDword)failure.code);
      dpWirePutStr (&reply, failure.message);
    }

  dpWireEnd (&reply, start);
  if (!reply.failed && !body.failed)
    {
      dpStreamSend (peer->stream, reply.data, reply.size);
    }

  dpBufferFree (&body);
  dpBufferFree (&reply);
}

static DPVoid
dpPeerReceive (DPVoid *user, const DPChar *data, DPSize size)
{
  DPPeer *peer = user;
  if (size == 0)
    {
      dpPeerDestroy (peer);

      return;
    }

  dpBufferAdd (&peer->input, data, size);
  while (peer->input.size >= DP_WIRE_HEAD)
    {
      DPReader in = { peer->input.data, DP_WIRE_HEAD };
      in.size = dpWireGetNum (&in);
      if (in.size > DP_WIRE_MAX)
        {
          dpPeerDestroy (peer);

          return;
        }

      if (peer->input.size < DP_WIRE_HEAD + in.size)
        {
          return;
        }

      dpPeerAnswer (peer, in);
      dpBufferDrop (&peer->input, DP_WIRE_HEAD + in.size);
    }

  if (peer->input.failed)
    {
      dpPeerDestroy (peer);
    }
}

static DPVoid
dpServerAccept (DPVoid *user, DPStream *stream)
{
  DPServer *server = user;
  DPPeer *peer = dpMemZalloc (sizeof (*peer));
  if (!peer)
    {
      dpStreamClose (stream);

      return;
    }

  peer->server = server;
  peer->stream = stream;
  peer->next = server->peers;
  server->peers = peer;
  dpStreamWatch (stream, dpPeerReceive, peer);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Internal
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPVoid
dpServerDestroy (DPServer *server)
{
  if (!server)
    {
      return;
    }

  while (server->peers)
    {
      dpPeerDestroy (server->peers);
    }

  dpMemFree (server);
}

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Definitions - Public
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

DPStatus
dpServe (DPManager *manager)
{
  if (manager->server)
    {
      return DP_OK;
    }

  DPServer *server = dpMemZalloc (sizeof (*server));
  if (!server)
    {
      return dpFailMem (&manager->error);
    }

  server->manager = manager;

  const DPChar *workdir = manager->host.workdir;
  DPInt code = 0;
  DPStatus status = dpLoopListen (manager->host.loop, workdir, dpServerAccept,
                                  server, &code);
  if (status == DP_OK)
    {
      manager->server = server;

      return DP_OK;
    }

  dpMemFree (server);

  return status == DP_ETAKEN
             ? dpFail (&manager->error, DP_ETAKEN,
                       "Another Daemon Pal control process already runs in %s",
                       workdir)
             : dpFailSys (&manager->error, status, code,
                          "Cannot accept clients in %s", workdir);
}
