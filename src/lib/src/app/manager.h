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

/* Insides of a manager. */

#ifndef DP_APP_MANAGER_H
#define DP_APP_MANAGER_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "bus/registry.h"
#include "core/ini.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Opaque server, which executes the commands of clients. */
typedef struct DPServer DPServer;

struct DPManager
{
  DPHost host;
  DPRegistry registry;
  DPServer *server;        /**< NULL unless it serves clients. */
  DPError error;           /**< Last failure. */
  volatile DPInt shutdown; /**< Set by dpShutdown(), from anywhere. */
  DPBool closing;          /**< The shutdown is under way. */
  DPQword deadline;        /**< When it ends at the latest. */
};

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Reads a process list and records a failure.
 *
 * @param manager Manager to read for.
 * @param path    File to read, or NULL for the list in the working directory.
 * @param create  Create a missing file instead of failing.
 * @param fn      Receives the processes.
 * @param user    Passed to fn.
 * @return DP_OK, DP_ESYS, or as for dpIniParse().
 */
DPStatus dpManagerRead (DPManager *manager, const DPChar *path, DPBool create,
                        DPIniFn fn, DPVoid *user);

/**
 * Checks that processes can be started, and records a failure.
 *
 * @param manager Manager to check.
 * @return DP_FALSE during a shutdown.
 */
DPBool dpManagerCanStart (DPManager *manager);

/**
 * Releases a server and its clients. Accepts NULL.
 *
 * @param server Server to destroy.
 */
DPVoid dpServerDestroy (DPServer *server);

#endif
