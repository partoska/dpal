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

/* Time, environment, files and paths. Paths are UTF-8 on every system. */

#ifndef DP_PLAT_SYSTEM_H
#define DP_PLAT_SYSTEM_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dptypes.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Types
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/** Opaque open file, from dpFileOpen(); released by dpFileClose(). */
typedef struct DPFile DPFile;

/** What to open a file for. */
typedef enum DPFileMode
{
  DP_FILE_READ = 0, /**< Read an existing file. */
  DP_FILE_WRITE,    /**< Write a new file, or replace the contents. */
  DP_FILE_APPEND    /**< Write at the end, creating the file. */
} DPFileMode;

/** Identity and size of a file. */
typedef struct DPFileInfo
{
  DPQword device; /**< Volume the file is on. */
  DPQword index;  /**< Number of the file on it; stays when renamed. */
  DPQword size;   /**< Size in bytes. */
} DPFileInfo;

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - System
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Describes a system error code.
 *
 * @param code Code from one of the functions of this layer.
 * @param out  Receives the text.
 * @param size Capacity of out in bytes.
 */
DPVoid dpSysErrorText (DPInt code, DPChar *out, DPSize size);

/**
 * Gets the system error code of lacking memory.
 */
DPInt dpSysOutOfMemory (DPVoid);

/**
 * Gets the system error code of a path that is too long.
 */
DPInt dpSysPathTooLong (DPVoid);

/**
 * Reads a clock that never goes back.
 *
 * @return Milliseconds since some point in the past.
 */
DPQword dpTimeNow (DPVoid);

/**
 * Suspends the calling thread.
 *
 * @param msec Milliseconds to wait.
 */
DPVoid dpTimeSleep (DPDword msec);

/**
 * Reads an environment variable.
 *
 * @param name Name of the variable.
 * @param out  Receives the value.
 * @param size Capacity of out in bytes.
 * @return DP_FALSE when it is not set, is empty or does not fit.
 */
DPBool dpEnvGet (const DPChar *name, DPChar *out, DPSize size);

/**
 * Finds the home directory of the user.
 *
 * @param out  Receives the path.
 * @param size Capacity of out in bytes.
 * @return DP_FALSE when it is unknown.
 */
DPBool dpEnvHome (DPChar *out, DPSize size);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Files
 *
 * Functions returning a DPInt return 0, or a system error code.
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Opens a file. New files are private to the user. Child processes do not
 * inherit it, and it can be renamed or removed while open.
 *
 * @param file Receives the open file.
 * @param path File to open.
 * @param mode What to open it for.
 */
DPInt dpFileOpen (DPFile **file, const DPChar *path, DPFileMode mode);

/**
 * Closes a file. Accepts NULL.
 *
 * @param file File to close.
 */
DPInt dpFileClose (DPFile *file);

/**
 * Reads up to size bytes.
 *
 * @param file File to read from.
 * @param data Receives the bytes.
 * @param size Capacity of data.
 * @param got  Receives the number of bytes; 0 at the end of the file.
 */
DPInt dpFileRead (DPFile *file, DPVoid *data, DPSize size, DPSize *got);

/**
 * Writes all of the bytes.
 *
 * @param file File to write to.
 * @param data Bytes to write.
 * @param size Number of bytes.
 */
DPInt dpFileWrite (DPFile *file, const DPVoid *data, DPSize size);

/**
 * Moves to a position from the start of the file.
 *
 * @param file   File to move in.
 * @param offset Position in bytes.
 */
DPInt dpFileSeek (DPFile *file, DPQword offset);

/**
 * Makes sure that what was written survives a power loss.
 *
 * @param file File to flush.
 */
DPInt dpFileSync (DPFile *file);

/**
 * Gets the identity and size of an open file.
 *
 * @param file File to inspect.
 * @param info Receives the details.
 */
DPInt dpFileInfo (DPFile *file, DPFileInfo *info);

/**
 * Gets the identity and size of a file by its path.
 *
 * @param path File to inspect.
 * @param info Receives the details.
 */
DPInt dpPathInfo (const DPChar *path, DPFileInfo *info);

/**
 * Removes a file.
 *
 * @param path File to remove.
 */
DPInt dpPathRemove (const DPChar *path);

/**
 * Renames a file, replacing the target.
 *
 * @param from Current path.
 * @param to   New path.
 */
DPInt dpPathRename (const DPChar *from, const DPChar *to);

/**
 * Tells whether an error code means that a file does not exist.
 *
 * @param code Code from one of the functions above.
 */
DPBool dpPathMissing (DPInt code);

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Declarations - Directories and paths
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

/**
 * Creates a directory private to the user. One that exists is fine.
 *
 * @param path Directory to create.
 * @return 0, or a system error code.
 */
DPInt dpDirCreate (const DPChar *path);

/**
 * Checks that a path is a directory.
 *
 * @param path Path to check.
 * @return 0, or a system error code.
 */
DPInt dpDirCheck (const DPChar *path);

/**
 * Finds the last component of a path.
 *
 * @param path Path to search.
 * @return Pointer into path after the last separator.
 */
const DPChar *dpPathBase (const DPChar *path);

/**
 * Follows the symbolic links of a path.
 *
 * @param path Path to resolve.
 * @param out  Receives the path of the file itself, or a copy of the path
 *             when there is no such file; DP_PATH_MAX bytes.
 */
DPVoid dpPathResolve (const DPChar *path, DPChar *out);

/**
 * Appends a path to a directory. An absolute path is taken as it is.
 *
 * @param dir  Directory, or NULL for the current one.
 * @param path Path to append.
 * @param out  Receives the result; may not overlap the inputs.
 * @param size Capacity of out in bytes.
 * @return DP_FALSE when the result does not fit.
 */
DPBool dpPathJoin (const DPChar *dir, const DPChar *path, DPChar *out,
                   DPSize size);

#endif
