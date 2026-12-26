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

/* Connection of a client to the loop that listens in a directory. */

#ifndef DP_PLAT_LINK_H
#define DP_PLAT_LINK_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dpal.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Opaque connection, from dpLinkOpen(); released by dpLinkClose(). */
typedef struct DPLink DPLink;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations
 *
 * These functions return DP_OK, DP_EOFFLINE when there is no other side
 * (anymore), DP_ETIMEOUT, or DP_ESYS with a system error code.
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Connects to the loop that listens in a directory.
 *
 * @param link Receives the connection.
 * @param dir  Absolute path of the directory.
 * @param code Receives the system error code.
 */
DPStatus dpLinkOpen (DPLink **link, const DPChar *dir, DPInt *code);

/**
 * Closes a connection. Accepts NULL.
 *
 * @param link Connection to close.
 */
DPVoid dpLinkClose (DPLink *link);

/**
 * Sends all of the data.
 *
 * @param link    Connection to send to.
 * @param data    Bytes to send.
 * @param size    Number of bytes.
 * @param timeout Longest wait for progress in milliseconds.
 * @param code    Receives the system error code.
 */
DPStatus dpLinkSend (DPLink *link, const DPVoid *data, DPSize size,
                     DPDword timeout, DPInt *code);

/**
 * Receives exactly size bytes.
 *
 * @param link    Connection to receive from.
 * @param data    Receives the bytes.
 * @param size    Number of bytes.
 * @param timeout Longest wait for progress in milliseconds.
 * @param code    Receives the system error code.
 */
DPStatus dpLinkRecv (DPLink *link, DPVoid *data, DPSize size, DPDword timeout,
                     DPInt *code);

#endif
