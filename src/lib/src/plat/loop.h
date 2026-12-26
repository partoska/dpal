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

/*
 * Waiting for everything at once: output of child processes, clients, and
 * wake-ups. Everything runs in the thread that calls dpLoopWait().
 */

#ifndef DP_PLAT_LOOP_H
#define DP_PLAT_LOOP_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dpal.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Opaque event loop, from dpLoopInit(); released by dpLoopDestroy(). */
typedef struct DPLoop DPLoop;

/** Opaque pipe or connection of a loop, released by dpStreamClose(). */
typedef struct DPStream DPStream;

/**
 * Receives what arrives on a stream.
 *
 * @param user Pointer given to dpStreamWatch().
 * @param data Bytes that arrived.
 * @param size Number of bytes; 0 when the other side is gone, after which
 *             the function is not called anymore.
 */
typedef DPVoid (*DPStreamFn) (DPVoid *user, const DPChar *data, DPSize size);

/**
 * Receives a new client. The function has to watch or close the stream.
 *
 * @param user   Pointer given to dpLoopListen().
 * @param stream Connection to the client.
 */
typedef DPVoid (*DPAcceptFn) (DPVoid *user, DPStream *stream);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Loop
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Allocates a loop.
 *
 * @return New loop, or NULL when the system has no resources for it.
 */
DPLoop *dpLoopInit (DPVoid);

/**
 * Stops listening, closes the streams left and releases a loop. Accepts
 * NULL.
 *
 * @param loop Loop to destroy.
 */
DPVoid dpLoopDestroy (DPLoop *loop);

/**
 * Waits until something happens and calls the functions it concerns.
 *
 * @param loop    Loop to run.
 * @param timeout Longest wait in milliseconds, or -1 for no limit.
 * @return 0, or a system error code when waiting is impossible.
 */
DPInt dpLoopWait (DPLoop *loop, DPInt timeout);

/**
 * Makes dpLoopWait() return. Safe to call from a signal handler or another
 * thread.
 *
 * @param loop Loop to wake.
 */
DPVoid dpLoopWake (DPLoop *loop);

/**
 * Accepts clients of a directory, unless another loop does already.
 *
 * @param loop Loop to accept in; it can do so once.
 * @param dir  Absolute path of the directory.
 * @param fn   Receives the clients.
 * @param user Passed to fn.
 * @param code Receives the system error code of a DP_ESYS.
 * @return DP_OK, DP_ETAKEN or DP_ESYS.
 */
DPStatus dpLoopListen (DPLoop *loop, const DPChar *dir, DPAcceptFn fn,
                       DPVoid *user, DPInt *code);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Streams
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Sets who receives the data of a stream. Without it nothing is read.
 *
 * @param stream Stream to watch.
 * @param fn     Function to call.
 * @param user   Passed to fn.
 */
DPVoid dpStreamWatch (DPStream *stream, DPStreamFn fn, DPVoid *user);

/**
 * Delivers what has arrived on a stream already, without waiting.
 *
 * @param stream Stream to read.
 */
DPVoid dpStreamDrain (DPStream *stream);

/**
 * Sends data, in the background when the other side is slow.
 *
 * @param stream Connection to send to.
 * @param data   Bytes to send; copied when needed.
 * @param size   Number of bytes.
 */
DPVoid dpStreamSend (DPStream *stream, const DPVoid *data, DPSize size);

/**
 * Closes a stream once what was sent has left. Its function is not called
 * anymore. Accepts NULL.
 *
 * @param stream Stream to close.
 */
DPVoid dpStreamClose (DPStream *stream);

#endif
