---
name: dpal
description: Use the Daemon Pal (dpal) CLI to manage process lifecycles — start a control process, then add, start, stop, restart, list, delete, import/export, persist, hot-reload an edited list, and read the logs of managed processes. Use when the user wants to run, supervise, or script long-running processes with dpal.
license: MIT
metadata:
  author: Partoska Laboratory
  version: "2.0.0"
---

# Daemon Pal (dpal)

Daemon Pal is a compact process supervisor. It runs in two modes:

- **Control process mode** (`-C`): the long-lived daemon that owns and supervises child processes.
- **Command executor mode** (default): a short-lived client that sends a single command to a running control process.

The usual workflow is: start one control process, then issue executor commands against it.

## Mental model

- A **control process** is scoped to a **working directory**. All executor commands target the control process found via that working directory, so the same `-D` must be used for the daemon and its clients.
- Working directory is resolved in this order: `-D/--dir` → `$DPAL_HOME` → `.dpal` in the home directory (`%USERPROFILE%` on Windows).
- **Processes** are identified by **NAME** or numeric **ID**. Most commands take one or more targets, or `-a/--all`.
- Several commands may run at the same time; the control process answers them one after another.
- A relative `Dir=` starts at the working directory of the control process. A relative `App=` with a slash (e.g. `./server`) resolves against `Dir`, and a bare name (e.g. `node`) is looked up on `PATH`, including one set with `Env=`.
- **IDs** are unique and never clash. An INI entry without `Id=` defaults to `0`. If the requested ID is taken, the lowest free ID ≥ it is used instead. Processes added with `-c` get the highest ID + 1. `-p`/`-e` write the assigned IDs back out, so they stay stable across restarts.

## Installation

Daemon Pal is available for macOS, Linux and Windows. This text describes version 2; check with `dpal --version`. If the environment cannot run installers, using portable binaries or building from source are the fallbacks.

### Step 1: Install dpal

#### Option A: Package manager (recommended)

Homebrew on macOS or Linux (x86_64 / arm64):

```bash
brew install partoska/tap/dpal
```

Scoop on Windows:

```powershell
scoop bucket add partoska https://github.com/partoska/scoop-bucket
scoop install partoska/dpal
```

npm on macOS, Linux (x64, arm64, armhf) or Windows (x64, arm64):

```bash
npm install -g @partoska/dpal
```

Prefer npm when Node.js is already available; prefer Homebrew when it is already the system's package manager.

#### Option B: Platform-specific binary from GitHub Releases

Download the latest release from GitHub:

**https://github.com/partoska/dpal/releases**

If network access is available and you want exact commands, resolve the latest release via the GitHub Releases API rather than inventing versioned URLs:

```bash
curl -L https://api.github.com/repos/partoska/dpal/releases/latest
```

Select the installer from `assets[].name`, use its `browser_download_url`, and verify against its `digest` when available. Do **not** hard-code a version or construct a release URL by guessing.

#### Choose the right asset

| Platform | Preferred interactive install | Portable/headless fallback |
|---|---|---|
| macOS | `dpal_<version>_darwin_universal.pkg` | `dpal_<version>_darwin_universal.tar.gz` or bare `dpal_<version>_darwin_universal` |
| Debian/Ubuntu amd64 | `dpal_<version>_linux_amd64.deb` | `dpal_<version>_linux_amd64.tar.gz` or bare `dpal_<version>_linux_amd64` |
| Debian/Ubuntu arm64 | `dpal_<version>_linux_arm64.deb` | `dpal_<version>_linux_arm64.tar.gz` or bare `dpal_<version>_linux_arm64` |
| Fedora/RHEL amd64 | `dpal_<version>_linux_amd64.rpm` | `dpal_<version>_linux_amd64.tar.gz` or bare `dpal_<version>_linux_amd64` |
| Fedora/RHEL arm64 | `dpal_<version>_linux_arm64.rpm` | `dpal_<version>_linux_arm64.tar.gz` or bare `dpal_<version>_linux_arm64` |
| Debian/Ubuntu armhf | `dpal_<version>_linux_armhf.deb` | `dpal_<version>_linux_armhf.tar.gz` or bare `dpal_<version>_linux_armhf` |
| Windows amd64 | `dpal_<version>_windows_amd64_setup.exe` or `.msi` | `dpal_<version>_windows_amd64.zip` or bare `dpal_<version>_windows_amd64.exe` |
| Windows arm64 | `dpal_<version>_windows_arm64_setup.exe` | `dpal_<version>_windows_arm64.zip` or bare `dpal_<version>_windows_arm64.exe` |

Use `uname -s` for OS and `uname -m` for CPU architecture. Map `x86_64` to `amd64`; map `aarch64` or `arm64` to `arm64`; map `armv6l` or `armv7l` to `armhf`. On Linux, inspect `/etc/os-release` to choose `.deb` for Debian/Ubuntu-family systems and `.rpm` for Fedora/RHEL-family systems.

#### Install examples

macOS package:

```bash
sudo installer -pkg ./dpal_<version>_darwin_universal.pkg -target /
```

Debian/Ubuntu:

```bash
sudo apt install ./dpal_<version>_linux_amd64.deb
```

Fedora/RHEL:

```bash
sudo dnf install ./dpal_<version>_linux_amd64.rpm
```

Portable tarball (Linux or macOS). The archive extracts into a `dpal_<version>_<platform>/` directory, and the binary sits under `bin/` on Linux and under `usr/local/bin/` on macOS, so locate it instead of assuming a path:

```bash
tar -xzf ./dpal_<version>_<platform>.tar.gz
mkdir -p ~/.local/bin
install -m 755 "$(find ./dpal_<version>_<platform> -type f -path '*/bin/dpal')" ~/.local/bin/dpal
```

Portable bare binary:

```bash
chmod +x ./dpal_<version>_<platform>
mkdir -p ~/.local/bin
mv ./dpal_<version>_<platform> ~/.local/bin/dpal
```

Make sure `~/.local/bin` is on `PATH` when using portable installs.

#### Verify downloaded assets

When the release API provides a `digest` such as `sha256:<hex>`, verify the downloaded file before installing:

```bash
shasum -a 256 ./dpal_<version>_<platform>.<ext>
```

Compare the output hash to the asset digest from the release API.

### Step 2: Verify the install

```bash
dpal --version
```

## Quick reference

```
dpal -C [-D workdir] [-i procs.ini] [-a] [--detach]   # start the control process
dpal [-D workdir] COMMAND [-w] [-F json] TARGET...|-a # send it a command
dpal -h                                               # full help
```

Exactly **one** command per invocation. Everything else is a modifier.

### Control process options (`-C`)

| Flag | Long | Meaning |
|------|------|---------|
| `-C` | `--control` | Start the control process (daemon). |
| `-D` | `--dir` | Working directory for this daemon. |
| `-i` | `--ini` | Load the process list from an INI file (relative paths resolve against the current directory; without `-i`, `<workdir>/dpal.ini` is loaded, created empty if missing). |
| `-a` | `--auto-start` | Start every process in the loaded list. |
| | `--detach` | Run in the background. Returns once commands can be executed; if the start fails, prints why and exits non-zero. |

### Commands

| Flag | Long | Takes | Meaning |
|------|------|-------|---------|
| `-l` | `--list` | targets / `-a` | List processes. |
| `-s` | `--start` | targets / `-a` | Start process(es). Fails if the program cannot be run. Starting a running one is no error. |
| `-t` | `--stop` | targets / `-a` | Stop process(es) and everything they have started. |
| `-r` | `--restart` | targets / `-a` | Stop, then start process(es). |
| `-c` | `--create` | `PROGRAM [args...]` | Add a process (stopped; start it with `-s`). |
| `-d` | `--delete` | targets / `-a` | Remove stopped process(es) from the list. |
| `-i` | `--import` | `FILE` | Add the processes of an INI file. |
| | `--reload` | `[-i FILE] [--dry-run] [-a]` | Make the list the same as `<workdir>/dpal.ini` (or `FILE`); unchanged processes keep running. See below. |
| `-e` | `--export` | `FILE` | Write the process list to an INI file. |
| `-p` | `--persist` | — | Save the list into the workdir so it reloads on next daemon start. |
| `-k` | `--kill` | — | Stop all processes and the control process. |
| `-L` | `--log` | targets / `-a` | Print the last lines of the logs, then follow them until interrupted. |

### Modifiers

| Flag | Long | Meaning |
|------|------|---------|
| `-D` | `--dir` | Working directory of the control process to talk to. |
| `-a` | `--all` | Apply the command to all processes instead of named targets. |
| `-w` | `--wait` | With `-s`, `-t`, `-r`, `-k`: return only when the processes run or have ended. |
| | `--timeout SEC` | With `-w`: longest wait (default 30). |
| `-F` | `--format FMT` | Any command but `-L`: `plain` (default), `json`, `csv`, or `one` (names). |
| `-n` | `--lines N` | With `-L`: number of last lines from each log (default 10). |
| | `--no-follow` | With `-L`: print the last lines and exit. |
| `-f` | `--force` | Accepted for compatibility; has no effect. |

### Exit codes

| Code | Meaning | What to do |
|------|---------|------------|
| 0 | Success | |
| 1 | Failure, e.g. the program cannot be started, or another daemon holds the workdir | Read stderr |
| 2 | Invalid arguments | Fix the command line |
| 3 | No control process is running for this workdir | Start one, or check `-D` |
| 4 | No such process | `dpal -l -a -F one` prints the names |
| 5 | `-w` timed out; the command still goes on | Wait longer, or look at `phase` |

With several targets every one is processed, and the code is that of the first failure.

### JSON output

Prefer `-F json` when you act on the result. `-l`, `-s`, `-t`, `-r`, `-c` and `-d` print an array of the processes concerned, one object per line:

```
$ dpal -l -a -F json
[
  {"id":1,"name":"api","state":"running","pid":1441,"restarts":0,"phase":"running","uptime":52,"lastExit":null,"stdout":"/home/me/.dpal/log/api-out.log","stderr":"/home/me/.dpal/log/api-err.log"},
  {"id":2,"name":"job","state":"running","pid":-1,"restarts":6,"phase":"waiting","uptime":0,"lastExit":{"code":1},"stdout":"/home/me/.dpal/log/job-out.log","stderr":"/home/me/.dpal/log/job-err.log"}
]
```

- `state` is `running` or `stopped`. `phase` is more exact: `running`, `stopped`, `stopping` (asked to end, still there), `waiting` (exited, will be started again), or `removing` (dropped by a reload, still ending).
- `pid` is `-1` when there is no process. `uptime` is in seconds. `restarts` counts automatic and manual restarts.
- `lastExit` is `null` (has not ended yet), `{"code":N}`, `{"signal":N}`, or `{"error":"Cannot run ..."}`.
- **A crash loop** looks like `restarts` growing, a small `uptime`, and a `lastExit` that is not `null`. Read the log at `stderr` next.
- Errors go to stderr, one per line: `{"error":"not_found","message":"Process not found: \"web\""}`. Values of `error`: `invalid`, `not_found`, `exists`, `active`, `start`, `syntax`, `taken`, `offline`, `timeout`, `protocol`, `memory`, `system`.
- The array on stdout stays well-formed even when a target fails. `-i`, `-e`, `-p` and `-k` print nothing on stdout with `-F json`.

### Plain output

```
$ dpal -l -a
   1: ticker           RUNNING  [   1441 ]        1 ↻
   3: crasher          RUNNING  [     -1 ]        6 ↻
   4: sleep            STOPPED  [     -1 ]        0 ↻
```

The columns are ID, NAME, state, PID, and restart count. `RUNNING` with PID `-1` means the process exited and is waiting to be started again.

`-l -a` prints `No processes` when the list is empty, `-c` prints the row of the new process, and `--reload` prints its changes or `Nothing to change`. The other commands print nothing on success: rely on the exit code.

### Logs

Each process gets its stdout and stderr captured into `<workdir>/log/<NAME>-out.log` and `<workdir>/log/<NAME>-err.log`. When `LogMaxSize` is set, these files rotate to `.0`, `.1`, … (up to `LogRotation` copies). To monitor processes, use `-L`:

```
$ dpal -L web worker -n 2 --no-follow
web    | GET /health 200
web    | GET /api/items 200
web    ! warning: slow query
worker | job 41 done
worker | job 42 done
```

Each line is prefixed with the process name (padded to the longest one) and `|` for stdout or `!` for stderr. The last `-n` lines of each log are printed one log after another, then new lines are printed as they arrive. Lines from different processes are ordered by arrival only (the logs carry no timestamps). Rotation is followed, including several rotations between two polls (every 200 ms), but output that rotates through all `LogRotation` files that fast is deleted before it can be printed. The backlog reaches into the rotated files, so with a tiny `LogMaxSize` its first line may be cut off where the oldest retained data begins. The process names are resolved once at startup, so `-L -a` does not pick up processes created later. While following, other dpal commands work normally.

## Common workflows

**Start the daemon and auto-start everything from a config:**
```bash
dpal -C -i procs.ini -a --detach
```

**Use an isolated working directory** (so multiple daemons can coexist):
```bash
dpal -C -D /srv/myapp/.dpal -a --detach
dpal -D /srv/myapp/.dpal -l -a       # query that specific daemon
```

**Add a process, then start it by name:**
```bash
dpal -c /usr/bin/nginx -g "daemon off;"   # everything after EXEC is the new process's argv
dpal -s nginx
```

The NAME is derived from the basename of EXEC. Characters other than letters, digits, `_` and `-` become `_`, and a non-letter first character becomes `p` (`./srv.sh` → `srv_sh`). On a name collision, `-1`, `-2`, … is appended. The process gets `Dir=` set to the directory you ran `dpal -c` from, and no `Env=` or other attributes. To set those, write an INI file and import it with `-i`, or `-p` persist, edit `<workdir>/dpal.ini`, and `--reload`.

**Inspect, control, and tear down:**
```bash
dpal -l -a            # list all processes (NAME, ID, state)
dpal -t web           # stop the "web" process
dpal -r 10            # restart process with ID 10
dpal -t -a            # stop all processes
dpal -k               # shut down the control process entirely
```

**Snapshot and restore configuration:**
```bash
dpal -e backup.ini    # export current list
dpal -p               # persist current list into workdir (survives daemon restart)
dpal -i more.ini      # import additional processes at runtime
```

**Start something and be sure that it runs:**
```bash
dpal -s web -w -F json            # exit code 0: it was started
sleep 2
dpal -l web -F json               # still "phase":"running" with a growing "uptime"?
dpal -L web -n 50 --no-follow     # if not, see why
```

**Deploy a new version of a program:**
```bash
dpal -t web -w && cp build/web /srv/web/ && dpal -s web -w
```

**After a crash of the control process** just start it again; nothing has to be cleaned up. Processes of the crashed one may still run: look for them before starting their list again.

## Changing a running setup

Edit the INI file, preview, then apply. Do not restart the control process for this.

```bash
dpal --reload --dry-run -F json   # what would change; does nothing
dpal --reload -a -F json          # apply, and start new processes
```

- Processes are matched by name. A changed `App`, `Dir`, `Arg` or `Env` restarts a running process. `RestartSec`, `StopSec`, `LogMaxSize`, `LogRotation` and `MaxMemory` apply without a restart. Everything unchanged keeps its PID.
- **Processes missing from the file are stopped and removed**, also those added with `-c` or `-i` that were never saved with `-p`. Always run `--dry-run` first, and ask before applying if it shows a `"change":"remove"` the user did not ask for.
- Use the right file: if the control process was started with `-i procs.ini`, pass `--reload -i procs.ini`. Otherwise `<workdir>/dpal.ini` is used, which may be old or empty.
- With `-F json` each row ends with `change`: `add`, `update`, `restart` or `remove`. No rows means that nothing changes.
- A mistake in the file exits with code 1 and changes nothing.
- It returns at once. Restarts go on in the background; `dpal -l -a -F json` shows them as `stopping`, `removing`, and then `running` or gone.
- `-p` overwrites `<workdir>/dpal.ini`, comments included. Do not run it between editing and reloading.

## INI process definition format

Each `[section]` is a process NAME. Import with `-i` (daemon `--ini` or executor `--import`).

```ini
; Comments must be on their own line; inline "; ..." becomes part of the value.
[ls]
; Numeric ID (optional; for targeting by ID).
Id=0
; Executable path and working directory for the child (both required).
App=/bin/ls
Dir=/opt
; argv[0] (conventionally the program name), then one Arg= line per argument.
Arg=ls
Arg=-l
Arg=-h
; Max log size before rotation, rotated logs to keep.
LogMaxSize=64
LogRotation=3
; Delay in seconds before restart.
RestartSec=10
; Seconds it gets to end after a stop before it is killed, together with
; everything it has started. Without it, a stop on macOS and Linux waits forever.
StopSec=5

[printenv]
App=printenv
Dir=/opt
Arg=printenv
Arg=ENV
; Environment variable for the child.
Env=(Name=ENV,Value=STAGE)
```

See `example/ecosystem.posix.ini` (macOS, Linux) and
`example/ecosystem.win.ini` (Windows) in the repo for working samples.

## Guidance for the agent

- Exit code 3 means that no control process runs for this workdir. Start one with `dpal -C --detach` (never `dpal -C` in the foreground of a non-interactive shell: it runs until stopped).
- Always pass the **same `-D`** to the control process and every command for it.
- Use one command per invocation, and `-F json` when you evaluate the result.
- `-s`, `-t` and `-r` return at once by default. Use `-w` when the next step depends on the result. A process that ignores a stop makes `-t -w` end with exit code 5; do not kill it on your own, since somebody left `StopSec` out on purpose. Ask, or suggest `StopSec=`.
- `-c/--create` consumes the rest of the command line as the program and its arguments; put it last.
- `-d` refuses to delete a running process (`active`). Stop it with `-t -w` first.
- `-p` writes `<workdir>/dpal.ini`. The next control process started without `-i` loads it, and with `-a` starts everything in it.
- `-L` without `--no-follow` runs until interrupted.
- `-k` is destructive (stops all supervised processes and the control process). `-t -a` stops processes but leaves the control process up. Confirm intent before running either against a live system.
- `MaxMemory=` is stored, but not enforced yet.
- Run `dpal -h` for the authoritative built-in help if flags seem to differ from this summary. Version 1 lacks `--reload`, `-w`, `--detach`, `StopSec=` and the exit codes above 1, and allows `-F` with `-l` only.
