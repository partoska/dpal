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

/**
 * @file dpal.h
 *
 * Daemon Pal starts processes, restarts them when they exit, and keeps their
 * output in rotated log files. The library has three parts:
 *
 * - DPManager runs processes within the calling program. With dpServe() it
 *   also takes commands from other programs; that is what `dpal -C` does.
 * - DPClient sends commands to such a manager in another program.
 * - DPTail follows the log files of processes.
 *
 * The library never prints. Every function that can fail returns a DPStatus,
 * and dpError(), dpClientError() and dpTailError() tell what went wrong.
 *
 * @code
 *   const DPChar *args[] = { "web", "--port", "8080", NULL };
 *   DPSpec spec;
 *   dpSpecInit (&spec);
 *   spec.name = "web";
 *   spec.app = "/usr/bin/web";
 *   spec.dir = "/srv/web";
 *   spec.args = args;
 *
 *   DPManager *manager = dpInit ("/var/lib/example");
 *   DPId id;
 *   if (dpAdd (manager, &spec, &id) != DP_OK
 *       || dpStart (manager, id) != DP_OK)
 *     {
 *       fprintf (stderr, "%s\n", dpError (manager)->message);
 *     }
 *
 *   while (dpRun (manager, -1))
 *     {
 *     }
 *   dpDestroy (manager);
 * @endcode
 */

#ifndef DPAL_H
#define DPAL_H

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Includes
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#include "dptypes.h"

/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 * Macros
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#define DP_VERSION_MAJOR 2
#define DP_VERSION_MINOR 0
#define DP_VERSION_PATCH 0

/** Version of libdpal, e.g. "2.0.0". */
#define DP_VERSION                                                            \
  DP_XSTR (DP_VERSION_MAJOR)                                                  \
  "." DP_XSTR (DP_VERSION_MINOR) "." DP_XSTR (DP_VERSION_PATCH)

#define DP_ERROR_MAX (1024)
#define DP_REASON_MAX (256)

/** Capacity of a process name, with the terminating NUL. */
#define DP_NAME_MAX (64)

/** Capacity enough for every path the library fills in. */
#define DP_PATH_MAX (4096)

/** Asks dpAdd() for an identifier above all others. */
#define DP_ID_ANY (-1)

/** Process identifier of a process that does not run. */
#define DP_PID_NONE (-1)

#ifdef __cplusplus
extern "C"
{
#endif

  /* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
   * Types
   * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

  /** Result of an operation: DP_OK, or a negative error code. */
  typedef enum DPStatus
  {
    DP_OK = 0, /**< Success. */

    DP_EARG = -1,     /**< Invalid argument. */
    DP_EMEM = -2,     /**< Out of memory. */
    DP_ESYS = -3,     /**< System call failed; DPError.code tells which way. */
    DP_ESYNTAX = -4,  /**< Malformed INI file; DPError.line tells where. */
    DP_EEXIST = -5,   /**< The name is taken by another process. */
    DP_EMISSING = -6, /**< No such process. */
    DP_EACTIVE = -7,  /**< The process has to be stopped first. */
    DP_ESTART = -8,   /**< The process could not be started. */
    DP_ETAKEN = -9,   /**< The working directory has a manager already. */
    DP_EOFFLINE = -10, /**< No control process runs, or it went away. */
    DP_EPROTO = -11,   /**< The control process speaks another protocol. */
    DP_ETIMEOUT = -12  /**< Nothing happened in time. */
  } DPStatus;

  /** Details of the most recent failure. */
  typedef struct DPError
  {
    DPStatus status;              /**< DP_OK until something fails. */
    DPSize line;                  /**< Offending line of a file, or 0. */
    DPInt code;                   /**< System error code, or 0. */
    DPChar message[DP_ERROR_MAX]; /**< Readable, e.g. "Cannot start web:
                                       No such file or directory". */
  } DPError;

  /** Identifier of a process: unique, never negative. */
  typedef DPInt DPId;

  /** What to run and how; prepare it with dpSpecInit(). */
  typedef struct DPSpec
  {
    DPId id;            /**< Wanted identifier, or DP_ID_ANY. When taken, the
                             next free one above it is used. */
    const DPChar *name; /**< Unique name: a letter, then letters, digits, _
                             and -. NULL derives one from app. */
    const DPChar *app;  /**< Executable. Without a slash it is looked up on
                             PATH; a relative one starts at dir. */
    const DPChar *dir;  /**< Directory to run in. A relative one starts at
                             the working directory of the manager. */
    const DPChar *const *args; /**< Arguments ending with NULL; the first
                                    is the program name, as in argv. */
    const DPChar *const *envs; /**< Variables "NAME=value" ending with NULL,
                                    added to the environment; or NULL. */
    DPQword maxMemory;   /**< Memory limit in bytes, 0 for none. Stored, but
                              not enforced yet. */
    DPQword logMaxSize;  /**< Size in bytes at which logs rotate, 0 for no
                              limit. */
    DPDword logRotation; /**< Rotated logs to keep, up to 255. */
    DPDword restartSec;  /**< Seconds before an exited process is started
                              again. */
    DPDword stopSec;     /**< Seconds a process has to end when asked to,
                              before it and those it started are killed. 0
                              for the default: wait forever; 10 seconds on
                              Windows. */
  } DPSpec;

  /** What a process is doing. */
  typedef enum DPState
  {
    DP_STOPPED = 0, /**< Not running, and stays so until started. */
    DP_RUNNING,     /**< Running. */
    DP_STOPPING,    /**< Asked to end, has not ended yet. */
    DP_WAITING,     /**< Exited or failed to start; about to be started. */
    DP_REMOVING     /**< Asked to end by dpReload(), which has removed it from
                         the list; gone once it has ended. */
  } DPState;

  /** How a process ended the last time. */
  typedef enum DPExit
  {
    DP_EXIT_NONE = 0, /**< It has not ended yet. */
    DP_EXIT_CODE,     /**< It exited; DPInfo.code is its exit code. */
    DP_EXIT_SIGNAL,   /**< A signal ended it; DPInfo.code is its number. On
                           Windows it is 9 for a process that was killed. */
    DP_EXIT_START     /**< It did not even start; DPInfo.reason says why, and
                           DPInfo.code is the system error code. */
  } DPExit;

  /** Snapshot of a process. */
  typedef struct DPInfo
  {
    DPId id;                      /**< Identifier. */
    DPChar name[DP_NAME_MAX];     /**< Name. */
    DPState state;                /**< What it is doing. */
    DPInt pid;                    /**< System identifier, or DP_PID_NONE. */
    DPDword restarts;             /**< Times it was started again. */
    DPQword uptime;               /**< Seconds since the start, 0 when it does
                                       not run. */
    DPExit exit;                  /**< How it ended the last time. */
    DPInt code;                   /**< Exit code, signal or error code. */
    DPChar reason[DP_REASON_MAX]; /**< Why it failed to start, or "". */
  } DPInfo;

  /** Processes of dpClientList(); release with dpInfoListFree(). */
  typedef struct DPInfoList
  {
    DPInfo *items; /**< count processes, by identifier. */
    DPSize count;  /**< Number of processes. */
  } DPInfoList;

  /** What dpReload() does to a process. */
  typedef enum DPChangeKind
  {
    DP_CHANGE_ADD = 1, /**< Added. */
    DP_CHANGE_UPDATE,  /**< Changed; it goes on if it runs. */
    DP_CHANGE_RESTART, /**< Changed and restarted. */
    DP_CHANGE_REMOVE   /**< Stopped, and removed once it has ended. */
  } DPChangeKind;

  /** Change made by dpReload(). */
  typedef struct DPChange
  {
    DPChangeKind kind; /**< What is done. */
    DPInfo info;       /**< The process afterwards; with DP_RELOAD_DRY_RUN as
                            it is now. */
  } DPChange;

  /** Changes made by dpReload(); release with dpChangeListFree(). */
  typedef struct DPChangeList
  {
    DPChange *items; /**< count changes: added processes come first, then
                          removed ones. */
    DPSize count;    /**< Number of changes. */
  } DPChangeList;

  /** Options of dpReload(), to be combined with |. */
  typedef enum DPReloadFlags
  {
    DP_RELOAD_DRY_RUN = 1, /**< Only find out what would change. */
    DP_RELOAD_START = 2    /**< Start added processes. */
  } DPReloadFlags;

  /** Output of a process; each has a log of its own. */
  typedef enum DPOutput
  {
    DP_STDOUT = 0, /**< Standard output. */
    DP_STDERR      /**< Standard error. */
  } DPOutput;

  /** Severity of a message about the work of a manager. */
  typedef enum DPLogLevel
  {
    DP_LOG_INFO = 0, /**< Processes starting, exiting and stopping. */
    DP_LOG_WARNING   /**< Problems the manager works around. */
  } DPLogLevel;

  /**
   * Receives the messages of a manager.
   *
   * @param user    Pointer given to dpLogSetHandler().
   * @param level   Severity of the message.
   * @param message Text without trailing newline.
   */
  typedef DPVoid (*DPLogFn) (DPVoid *user, DPLogLevel level,
                             const DPChar *message);

  /**
   * Receives a line of a log from a follower.
   *
   * @param user   Pointer given to dpTailInit().
   * @param name   Name of the process.
   * @param output Output the line comes from.
   * @param line   Text without newline; not NUL-terminated.
   * @param size   Number of bytes.
   * @return DP_FALSE to give up, e.g. when the line cannot be written.
   */
  typedef DPBool (*DPTailFn) (DPVoid *user, const DPChar *name,
                              DPOutput output, const DPChar *line,
                              DPSize size);

  /** Opaque manager, from dpInit(); released by dpDestroy(). */
  typedef struct DPManager DPManager;

  /** Opaque client, from dpClientInit(); released by dpClientDestroy(). */
  typedef struct DPClient DPClient;

  /** Opaque log follower, from dpTailInit(); released by dpTailDestroy(). */
  typedef struct DPTail DPTail;

  /* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
   * Declarations - General
   * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

  /**
   * Describes a status code.
   *
   * @param status Status to describe.
   * @return Static, human-readable text.
   */
  const DPChar *dpStatusText (DPStatus status);

  /**
   * Sets the defaults of a specification: any identifier, no limits, one
   * rotated log, no delays. Name, app, dir and args are left to fill in.
   *
   * @param spec Specification to prepare.
   */
  DPVoid dpSpecInit (DPSpec *spec);

  /**
   * Finds the working directory, which holds the process list and the logs:
   * dir itself, else $DPAL_HOME, else .dpal in the home directory (created
   * when missing), else the current directory.
   *
   * @param dir   Wanted directory, or NULL.
   * @param out   Receives the absolute path.
   * @param size  Capacity of out in bytes; DP_PATH_MAX is enough.
   * @param error Receives the details of a failure, unless NULL.
   * @return DP_OK on success, DP_EARG when the path is too long, or DP_ESYS
   *         when it is no directory.
   */
  DPStatus dpWorkdir (const DPChar *dir, DPChar *out, DPSize size,
                      DPError *error);

  /**
   * Builds the path of the log of a process: "log/NAME-out.log" or
   * "log/NAME-err.log" in the working directory. Rotated logs have .0, .1
   * and so on appended, .0 being the newest.
   *
   * @param workdir Working directory.
   * @param name    Name of the process.
   * @param output  Output to get the log of.
   * @param out     Receives the path.
   * @param size    Capacity of out in bytes; DP_PATH_MAX is enough.
   * @return DP_OK on success, or DP_EARG for an invalid name or when the path
   *         does not fit.
   */
  DPStatus dpLogPath (const DPChar *workdir, const DPChar *name,
                      DPOutput output, DPChar *out, DPSize size);

  /* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
   * Declarations - Manager
   * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

  /**
   * Allocates a manager without processes. On Unix it handles SIGCHLD while
   * it exists, and calls the handler that was set before.
   *
   * Except for dpShutdown(), a manager is to be used by one thread.
   *
   * @param workdir Working directory, as for dpWorkdir(). Not touched until
   *                a process starts or dpServe() is called.
   * @return New manager, or NULL when out of memory or the directory is not
   *         usable; dpWorkdir() tells why.
   */
  DPManager *dpInit (const DPChar *workdir);

  /**
   * Releases a manager. Processes still running are left behind; stop them
   * with dpShutdown() before. Accepts NULL.
   *
   * @param manager Manager to destroy.
   */
  DPVoid dpDestroy (DPManager *manager);

  /**
   * Gets the details of the last failure.
   *
   * @param manager Manager to inspect.
   * @return Error record owned by the manager.
   */
  const DPError *dpError (const DPManager *manager);

  /**
   * Sets who receives messages about the work of the manager. Without a
   * handler they are dropped.
   *
   * @param manager Manager to modify.
   * @param handler Function to call, or NULL.
   * @param user    Passed to handler.
   */
  DPVoid dpLogSetHandler (DPManager *manager, DPLogFn handler, DPVoid *user);

  /**
   * Takes over the working directory and accepts commands of DPClient. A
   * directory has one such manager at a time, even after a crash.
   *
   * @param manager Manager to serve.
   * @return DP_OK on success, DP_ETAKEN when another one serves the
   *         directory, or DP_ESYS.
   */
  DPStatus dpServe (DPManager *manager);

  /**
   * Does the work of the manager: waits until something happens, then stores
   * output, notices exits, starts what is due and answers clients. Call it in
   * a loop.
   *
   * @param manager Manager to run.
   * @param timeout Longest wait in milliseconds, 0 not to wait, or -1 to wait
   *                as long as it takes.
   * @return DP_TRUE to go on, DP_FALSE at the end: after dpShutdown(), once
   *         every process has ended or did not in time, or when the manager
   *         cannot wait anymore. dpError() has DP_OK in the first case.
   */
  DPBool dpRun (DPManager *manager, DPInt timeout);

  /**
   * Asks the manager to stop every process and dpRun() to return DP_FALSE
   * when done: after 16 seconds at the latest, or more when a process has a
   * longer stopSec. Safe to call from a signal handler or another thread.
   *
   * @param manager Manager to shut down.
   */
  DPVoid dpShutdown (DPManager *manager);

  /* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
   * Declarations - Processes
   * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

  /**
   * Adds a process, not running yet.
   *
   * @param manager Manager to add to.
   * @param spec    What to run; the manager keeps a copy.
   * @param id      Receives the identifier, unless NULL.
   * @return DP_OK on success, DP_EEXIST for a taken name, or another DP_E*
   *         code.
   */
  DPStatus dpAdd (DPManager *manager, const DPSpec *spec, DPId *id);

  /**
   * Removes a stopped process. Its logs stay.
   *
   * @param manager Manager to remove from.
   * @param id      Process to remove.
   * @return DP_OK on success, DP_EMISSING, or DP_EACTIVE.
   */
  DPStatus dpRemove (DPManager *manager, DPId id);

  /**
   * Starts a stopped process. One that is stopping is started again once it
   * has ended; one that runs or waits for its restart is left alone.
   *
   * @param manager Manager of the process.
   * @param id      Process to start.
   * @return DP_OK on success, DP_EMISSING, DP_EACTIVE for one that is being
   *         removed, or DP_ESTART; it is then tried again after its
   * restartSec.
   */
  DPStatus dpStart (DPManager *manager, DPId id);

  /**
   * Asks a process to end, together with the processes it has started:
   * SIGTERM to its process group, Ctrl-Break on Windows. After its stopSec
   * they are killed. Calling it again sends the signal again.
   *
   * @param manager Manager of the process.
   * @param id      Process to stop.
   * @return DP_OK on success, or DP_EMISSING. The process ends later, within
   *         dpRun().
   */
  DPStatus dpStop (DPManager *manager, DPId id);

  /**
   * Stops a process as dpStop() does and starts it once it has ended. One
   * that does not run is started right away, without waiting for its
   * restartSec.
   *
   * @param manager Manager of the process.
   * @param id      Process to restart.
   * @return DP_OK on success, DP_EMISSING, DP_EACTIVE for one that is being
   *         removed, or DP_ESTART.
   */
  DPStatus dpRestart (DPManager *manager, DPId id);

  /**
   * Gets the number of processes.
   *
   * @param manager Manager to inspect.
   * @return Number of processes.
   */
  DPSize dpCount (const DPManager *manager);

  /**
   * Gets a process by position, ordered by identifier.
   *
   * @param manager Manager to inspect.
   * @param index   Position below dpCount().
   * @param info    Receives the snapshot.
   * @return DP_FALSE when out of range.
   */
  DPBool dpAt (const DPManager *manager, DPSize index, DPInfo *info);

  /**
   * Finds a process by its name or identifier.
   *
   * @param manager Manager to search.
   * @param target  Name, or identifier in decimal digits.
   * @param info    Receives the snapshot.
   * @return DP_OK on success, or DP_EMISSING.
   */
  DPStatus dpFind (DPManager *manager, const DPChar *target, DPInfo *info);

  /* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
   * Declarations - Process list
   * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

  /**
   * Adds the processes of an INI file. On failure those before the error
   * stay.
   *
   * @param manager Manager to add to.
   * @param path    File to read, or NULL for dpal.ini in the working
   *                directory, which is created when missing.
   * @return DP_OK on success, DP_ESYNTAX, DP_EEXIST or another DP_E* code.
   */
  DPStatus dpLoad (DPManager *manager, const DPChar *path);

  /**
   * Makes the process list the same as an INI file, by name:
   *
   * - A process that is not in the list yet is added.
   * - One that is not in the file is stopped as dpStop() does, and removed
   *   once it has ended. Until then it is in DP_REMOVING.
   * - One with another App, Dir, Arg or Env is changed, and restarted as
   *   dpRestart() does if it runs.
   * - Other settings are changed without a restart.
   * - The rest is left alone.
   *
   * An Id matters only to a process that is added. On failure nothing has
   * changed.
   *
   * @param manager Manager to change.
   * @param path    File to read, or NULL for dpal.ini in the working
   *                directory. It has to exist.
   * @param flags   DPReloadFlags, or 0.
   * @param changes Receives what was changed; release with
   *                dpChangeListFree(). A process that fails to start is in
   *                DP_WAITING with DP_EXIT_START.
   * @return DP_OK on success, DP_ESYNTAX, DP_EEXIST for a name used twice, or
   *         another DP_E* code.
   */
  DPStatus dpReload (DPManager *manager, const DPChar *path, DPDword flags,
                     DPChangeList *changes);

  /**
   * Releases the changes of a list.
   *
   * @param changes List to empty.
   */
  DPVoid dpChangeListFree (DPChangeList *changes);

  /**
   * Writes the process list to an INI file. Processes in DP_REMOVING are left
   * out.
   *
   * @param manager Manager to save.
   * @param path    File to write, or NULL for dpal.ini in the working
   *                directory, which is replaced at once, never left half
   *                written.
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpSave (DPManager *manager, const DPChar *path);

  /* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
   * Declarations - Client
   * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

  /**
   * Allocates a client, not connected yet.
   *
   * @return New client, or NULL when out of memory.
   */
  DPClient *dpClientInit (void);

  /**
   * Disconnects and releases a client. Accepts NULL.
   *
   * @param client Client to destroy.
   */
  DPVoid dpClientDestroy (DPClient *client);

  /**
   * Gets the details of the last failure, on either side.
   *
   * @param client Client to inspect.
   * @return Error record owned by the client.
   */
  const DPError *dpClientError (const DPClient *client);

  /**
   * Connects to the manager that serves a working directory.
   *
   * @param client  Client to connect.
   * @param workdir Working directory, as for dpWorkdir().
   * @return DP_OK on success, DP_EOFFLINE when none serves it, or another
   *         DP_E* code.
   */
  DPStatus dpClientOpen (DPClient *client, const DPChar *workdir);

  /**
   * Lists processes.
   *
   * @param client Client to use.
   * @param target Name or identifier of one, or NULL for all.
   * @param list   Receives the processes; release with dpInfoListFree().
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientList (DPClient *client, const DPChar *target,
                         DPInfoList *list);

  /**
   * Releases the processes of a list.
   *
   * @param list List to empty.
   */
  DPVoid dpInfoListFree (DPInfoList *list);

  /**
   * Adds a process; see dpAdd().
   *
   * @param client Client to use.
   * @param spec   What to run.
   * @param info   Receives the new process, unless NULL.
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientAdd (DPClient *client, const DPSpec *spec, DPInfo *info);

  /**
   * Removes a stopped process; see dpRemove().
   *
   * @param client Client to use.
   * @param target Name or identifier.
   * @param info   Receives the process as it was, unless NULL.
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientRemove (DPClient *client, const DPChar *target,
                           DPInfo *info);

  /**
   * Starts a process; see dpStart().
   *
   * @param client Client to use.
   * @param target Name or identifier.
   * @param info   Receives the process, unless NULL.
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientStart (DPClient *client, const DPChar *target,
                          DPInfo *info);

  /**
   * Asks a process to end; see dpStop() and dpClientAwait().
   *
   * @param client Client to use.
   * @param target Name or identifier.
   * @param info   Receives the process, unless NULL.
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientStop (DPClient *client, const DPChar *target, DPInfo *info);

  /**
   * Restarts a process; see dpRestart() and dpClientAwait().
   *
   * @param client Client to use.
   * @param target Name or identifier.
   * @param info   Receives the process, unless NULL.
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientRestart (DPClient *client, const DPChar *target,
                            DPInfo *info);

  /**
   * Waits until a process is in a state, e.g. DP_STOPPED after
   * dpClientStop() or DP_RUNNING after dpClientRestart().
   *
   * @param client  Client to use.
   * @param target  Name or identifier.
   * @param state   State to wait for.
   * @param timeout Longest wait in milliseconds.
   * @param info    Receives the process, unless NULL.
   * @return DP_OK on success, DP_ETIMEOUT, DP_ESTART when it is to run but
   *         fails to start, DP_EMISSING when it is not in the list (anymore),
   *         or another DP_E* code.
   */
  DPStatus dpClientAwait (DPClient *client, const DPChar *target,
                          DPState state, DPDword timeout, DPInfo *info);

  /**
   * Adds the processes of an INI file; see dpLoad().
   *
   * @param client Client to use.
   * @param path   File to read, relative to the current directory.
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientLoad (DPClient *client, const DPChar *path);

  /**
   * Makes the process list the same as an INI file; see dpReload().
   *
   * @param client  Client to use.
   * @param path    File to read, relative to the current directory, or NULL
   *                for the list loaded on the next start.
   * @param flags   DPReloadFlags, or 0.
   * @param changes Receives what was changed; release with
   *                dpChangeListFree().
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientReload (DPClient *client, const DPChar *path, DPDword flags,
                           DPChangeList *changes);

  /**
   * Writes the process list to an INI file; see dpSave().
   *
   * @param client Client to use.
   * @param path   File to write, relative to the current directory, or NULL
   *               for the list loaded on the next start.
   * @return DP_OK on success, or a DP_E* code.
   */
  DPStatus dpClientSave (DPClient *client, const DPChar *path);

  /**
   * Shuts the manager down; see dpShutdown().
   *
   * @param client  Client to use.
   * @param timeout Longest wait for its end in milliseconds, 0 not to wait.
   * @return DP_OK on success, DP_ETIMEOUT, or another DP_E* code.
   */
  DPStatus dpClientShutdown (DPClient *client, DPDword timeout);

  /* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
   * Declarations - Logs
   * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

  /**
   * Allocates a log follower. It reads the log files, so it needs no manager
   * and no connection.
   *
   * @param workdir Working directory, as for dpWorkdir().
   * @param handler Receives the lines; those longer than 4096 bytes arrive in
   *                pieces.
   * @param user    Passed to handler.
   * @return New follower, or NULL when out of memory or the directory is not
   *         usable.
   */
  DPTail *dpTailInit (const DPChar *workdir, DPTailFn handler, DPVoid *user);

  /**
   * Releases a follower. Accepts NULL.
   *
   * @param tail Follower to destroy.
   */
  DPVoid dpTailDestroy (DPTail *tail);

  /**
   * Gets the details of the last failure.
   *
   * @param tail Follower to inspect.
   * @return Error record owned by the follower.
   */
  const DPError *dpTailError (const DPTail *tail);

  /**
   * Adds a process to follow, before dpTailStart(). Its logs need not exist
   * yet. Adding it again changes nothing.
   *
   * @param tail Follower to modify.
   * @param name Name of the process.
   * @return DP_OK on success, or DP_EARG or DP_EMEM.
   */
  DPStatus dpTailAdd (DPTail *tail, const DPChar *name);

  /**
   * Delivers the last lines of each log, one log after another.
   *
   * @param tail  Follower to start.
   * @param lines Number of lines per log, rotated files included.
   * @return DP_OK on success, or DP_ESYS.
   */
  DPStatus dpTailStart (DPTail *tail, DPSize lines);

  /**
   * Delivers the lines that arrived since the last call; meant to be called
   * a few times a second. It keeps up with log rotation. A line without
   * its newline is delivered once no more of it arrives.
   *
   * @param tail Follower to poll.
   * @return DP_OK on success, or DP_ESYS.
   */
  DPStatus dpTailPoll (DPTail *tail);

  /**
   * Delivers the lines still waiting for their newline.
   *
   * @param tail Follower to flush.
   * @return DP_OK on success, or DP_ESYS.
   */
  DPStatus dpTailFlush (DPTail *tail);

#ifdef __cplusplus
}
#endif

#endif
