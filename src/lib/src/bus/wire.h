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
 * Messages between a client and a manager.
 *
 * A message is its size (4 bytes, this field excluded), then fields. Numbers
 * are little-endian, strings are preceded by their size. A request starts
 * with the version and the command, a reply with the version and the
 * failure, if any.
 *
 * Structures are preceded by their size as well: fields may be added at
 * their end without a new version. An older reader skips them, and a newer
 * one reads zeros and empty strings when they are missing.
 */

#ifndef DP_BUS_WIRE_H
#define DP_BUS_WIRE_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "core/buffer.h"
#include "dpal.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_WIRE_VERSION (1)

/** Size of the size field in front of a message. */
#define DP_WIRE_HEAD (4)

/** Largest message accepted. */
#define DP_WIRE_MAX (16 * 1024 * 1024)

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** What a client asks for. The numbers are part of the protocol. */
typedef enum DPCommand
{
  DP_CMD_LIST = 1,     /**< Target, or "" for all. */
  DP_CMD_ADD = 2,      /**< Specification. */
  DP_CMD_REMOVE = 3,   /**< Target. */
  DP_CMD_START = 4,    /**< Target. */
  DP_CMD_STOP = 5,     /**< Target. */
  DP_CMD_RESTART = 6,  /**< Target. */
  DP_CMD_LOAD = 7,     /**< Path. */
  DP_CMD_SAVE = 8,     /**< Path, or "" for the list of the manager. */
  DP_CMD_SHUTDOWN = 9, /**< Nothing. */
  DP_CMD_RELOAD = 10   /**< Path, or "" for the list of the manager, and
                            DPReloadFlags. */
} DPCommand;

/** Rest of a message to read. */
typedef struct DPReader
{
  const DPChar *data; /**< Next byte. */
  DPSize size;        /**< Bytes left. */
} DPReader;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Writing
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Starts a message or a structure, leaving space for its size.
 *
 * @param out Buffer to append to.
 * @return Position for dpWireEnd().
 */
DPSize dpWireBegin (DPBuffer *out);

/**
 * Ends a message or a structure by filling in its size.
 *
 * @param out   Buffer it is in.
 * @param start Position from dpWireBegin().
 */
DPVoid dpWireEnd (DPBuffer *out, DPSize start);

/** Appends a number of 4 bytes. */
DPVoid dpWirePutNum (DPBuffer *out, DPDword number);

/** Appends a number of 8 bytes. */
DPVoid dpWirePutBig (DPBuffer *out, DPQword number);

/** Appends a string; NULL is sent as an empty one. */
DPVoid dpWirePutStr (DPBuffer *out, const DPChar *str);

/** Appends a specification. */
DPVoid dpWirePutSpec (DPBuffer *out, const DPSpec *spec);

/** Appends a snapshot of a process. */
DPVoid dpWirePutInfo (DPBuffer *out, const DPInfo *info);

/** Appends a change made by a reload. */
DPVoid dpWirePutChange (DPBuffer *out, const DPChange *change);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Reading
 *
 * Beyond the end of the data there are zeros and empty strings.
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Reads a number of 4 bytes. */
DPDword dpWireGetNum (DPReader *in);

/** Reads a number of 8 bytes. */
DPQword dpWireGetBig (DPReader *in);

/** Reads a string, which stays in the message. Never NULL. */
const DPChar *dpWireGetStr (DPReader *in);

/**
 * Reads a specification, whose strings stay in the message.
 *
 * @param in   Message to read.
 * @param spec Receives the specification.
 * @return Memory to release with dpMemFree() after use, or NULL when there is
 *         none left.
 */
DPVoid *dpWireGetSpec (DPReader *in, DPSpec *spec);

/** Reads a snapshot of a process. */
DPVoid dpWireGetInfo (DPReader *in, DPInfo *info);

/** Reads a change made by a reload. */
DPVoid dpWireGetChange (DPReader *in, DPChange *change);

#endif
