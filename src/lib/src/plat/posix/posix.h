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

/* What the POSIX sources of the platform layer share. */

#ifndef DP_PLAT_POSIX_H
#define DP_PLAT_POSIX_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "plat/loop.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Descriptors
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Opens a pipe that child processes do not inherit. Its descriptors stay
 * clear of standard input and outputs, even when those are closed.
 *
 * @param fds Receives the read and the write end.
 * @return 0, or an error number.
 */
DPInt dpFdPipe (DPInt fds[2]);

/**
 * Closes a descriptor. Accepts -1.
 *
 * @param fd Descriptor to close.
 */
DPVoid dpFdClose (DPInt fd);

/**
 * Keeps a descriptor from being inherited, and from blocking when asked.
 *
 * @param fd    Descriptor to set up.
 * @param block DP_FALSE for reads and writes that never wait.
 * @return 0, or an error number.
 */
DPInt dpFdSetup (DPInt fd, DPBool block);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Sockets
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Opens the socket of a directory.
 *
 * @param fd     Receives a blocking socket.
 * @param dir    Absolute path of the directory.
 * @param listener DP_TRUE to create the socket and listen, DP_FALSE to connect
 *               to it.
 * @return 0, or an error number.
 */
DPInt dpSocketOpen (DPInt *fd, const DPChar *dir, DPBool listener);

/**
 * Removes the socket of a directory.
 *
 * @param dir Absolute path of the directory.
 */
DPVoid dpSocketRemove (const DPChar *dir);

/**
 * Sends without waiting and without raising SIGPIPE.
 *
 * @param fd   Socket to send to.
 * @param data Bytes to send.
 * @param size Number of bytes.
 * @param sent Receives the number of bytes sent.
 * @return 0, or an error number; EAGAIN when the socket is full.
 */
DPInt dpSocketSend (DPInt fd, const DPVoid *data, DPSize size, DPSize *sent);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Streams
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Adds a descriptor to a loop, which then owns it.
 *
 * @param loop Loop to add to.
 * @param fd   Descriptor to read; not to block.
 * @return New stream, or NULL when out of memory; fd is then closed.
 */
DPStream *dpStreamInit (DPLoop *loop, DPInt fd);

#endif
