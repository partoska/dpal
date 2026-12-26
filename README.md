<p align="center">
  <img src="img/logo-mark.svg" width="160" alt="Daemon Pal logo">
</p>

# Daemon Pal

[![Version](https://img.shields.io/badge/version-2.0.0-blue.svg)](https://github.com/partoska/dpal/releases/tag/v2.0.0)
[![License](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE.txt)
[![Build](https://github.com/partoska/dpal/actions/workflows/build.yml/badge.svg)](https://github.com/partoska/dpal/actions/workflows/build.yml)
[![npm](https://img.shields.io/npm/v/@partoska/dpal.svg)](https://www.npmjs.com/package/@partoska/dpal)

Daemon Pal keeps programs running. One control process starts them, restarts
them when they exit, and keeps their output in rotated log files; short commands
tell it what to do. It is a single native executable without dependencies, and
its control process takes less than 2 MB of memory.

The same functions are available to C programs as a library, `libdpal`.

## Features

- Starts, stops, restarts and lists processes, one by one or all at once.
- Reads and writes lists of processes as INI files.
- Captures output into log files, rotates them, and follows them (`-L`).
- Stops a process together with everything it has started.
- Applies an edited list to the running processes and leaves the unchanged ones
  alone (`--reload`).
- Restores the list of processes when the control process starts again.
- Prints JSON, CSV or plain names for scripts and agents, with meaningful exit
  codes.
- Runs any number of independent control processes, one per working directory.

## Supported Platforms

| OS      | Architectures                                |
| ------- | -------------------------------------------- |
| macOS   | Universal (Intel & Apple Silicon), macOS 11+ |
| Linux   | amd64, arm64, armhf (ARMv6+)                 |
| Windows | amd64, arm64, Windows 10+                    |

## Installation

### Homebrew (macOS, Linux amd64/arm64)

```bash
brew install partoska/tap/dpal
```

### APT (Debian 13+, Ubuntu 24.04+, amd64/arm64/armhf)

```bash
curl -fsSL https://partoska.github.io/apt/setup.sh | sudo sh
sudo apt install dpal
```

### Scoop (Windows)

```powershell
scoop bucket add partoska https://github.com/partoska/scoop-bucket
scoop install partoska/dpal
```

### npm (macOS, Linux amd64/arm64/armhf, Windows)

```bash
npm install -g @partoska/dpal
```

### Packages and binaries

Every [GitHub release](https://github.com/partoska/dpal/releases) ships a macOS
`.pkg`, Linux `.deb` (amd64, arm64, armhf) and `.rpm` (amd64, arm64) packages,
Windows installers (`_setup.exe` for amd64 and arm64, `.msi` for amd64),
`.tar.gz` and `.zip` archives, bare binaries, and a `SHA256SUMS` file. The
packages contain the library with its headers as well. For example, on Raspberry
Pi OS (32-bit):

```bash
sudo apt install ./dpal_<version>_linux_armhf.deb
```

### Build from source

Prerequisites: CMake 3.20+ and a C99 compiler (GCC, Clang, MinGW-w64 or MSVC).
On macOS and Linux plain `make` works too.

```bash
git clone https://github.com/partoska/dpal && cd dpal
./build.sh
sudo ./install.sh
```

### Agent skill

An agent skill teaches AI coding agents how to drive the `dpal` CLI (modes,
flags, INI format, and common workflows). Its source is in
[`skills/dpal/`](skills/dpal/SKILL.md). Install it into your agent (Claude Code,
Codex, Cursor, and others) with:

```bash
npx skills add partoska/dpal
```

Every release also ships `dpal_<version>_skill.zip`, which can be uploaded as a
custom skill in Claude.

## Usage

Start the control process, then give it something to do:

```bash
dpal -C --detach                          # Start the control process.
dpal -c /usr/bin/python3 -m http.server   # Add a process.
dpal -s python3                           # Start it.
dpal -l -a                                # List all processes.
dpal -L python3                           # Follow its output.
dpal -p                                   # Keep the list for the next time.
dpal -k                                   # Stop everything.
```

`dpal -h` prints all options, `dpal -V` the version.

### Control process

```bash
dpal -C [-D workdir] [-i procs.ini] [-a] [--detach]
```

- `-C, --control`: Starts the control process.
- `-D, --dir`: Working directory (see [below](#working-directory)).
- `-i, --ini`: Loads the processes of a file instead of `dpal.ini` in the
  working directory.
- `-a, --auto-start`: Starts each process of the list.
- `--detach`: Runs in the background. Returns once commands can be executed, or
  with an error when the start has failed.
- `-f, --force`: Accepted, but has no effect anymore: a crashed control process
  does not get in the way of a new one.

### Commands

```bash
dpal [-D workdir] COMMAND [-w [--timeout seconds]] [-F format] -a | PROCESS...
dpal [-D workdir] -c PROGRAM [ARGUMENT...]
dpal [-D workdir] -i | -e procs.ini
dpal [-D workdir] --reload [--dry-run] [-i procs.ini] [-a] [-F format]
dpal [-D workdir] -p | -k [-w]
dpal [-D workdir] -L [-n lines] [--no-follow] -a | PROCESS...
```

A `PROCESS` is a name or an ID; `-a, --all` stands for all of them.

- `-l, --list`: Lists processes.
- `-s, --start`: Starts a process.
- `-t, --stop`: Stops a process and those it has started
  (see [below](#stopping)).
- `-r, --restart`: Stops and starts a process.
- `-d, --delete`: Removes a stopped process from the list.
- `-c, --create`: Adds a process that runs in the current directory. Everything
  that follows belongs to it.
- `-i, --import`: Adds the processes of a file.
- `--reload`: Makes the list the same as `dpal.ini` in the working directory, or
  as the file of `-i` (see [below](#reloading)).
- `-e, --export`: Writes the list to a file.
- `-p, --persist`: Writes the list to `dpal.ini` in the working directory, which
  the next control process loads.
- `-k, --kill`: Stops all processes and the control process.
- `-L, --log`: Prints the last lines of the logs and follows them until
  interrupted. Each line is prefixed with the process name and `|` for stdout or
  `!` for stderr.

Options of commands:

- `-w, --wait`: With `-s`, `-t`, `-r` and `-k`, waits until it is done.
- `--timeout`: Longest wait in seconds (default: 30).
- `-F, --format`: Output format: `plain` (default), `json`, `csv`, or `one`
  (process names only, one per line).
- `-n, --lines`: Number of last lines `-L` prints from each log (default: 10).
- `--no-follow`: Makes `-L` exit after the last lines.

### Exit codes

| Code | Meaning                                                 |
| ---- | ------------------------------------------------------- |
| 0    | Success                                                 |
| 1    | Failure, e.g. a program that cannot be started          |
| 2    | Invalid arguments                                       |
| 3    | No control process is running                           |
| 4    | Process not found                                       |
| 5    | `--wait` has reached its timeout; the command goes on   |

With several processes, all of them are handled, and the code is that of the
first failure.

### Plain output

`-l` prints the processes it is asked for, or `No processes`; `-c` prints the
new one with its ID and name; `--reload` prints what it changes. Other commands
print nothing unless they fail. Errors go to standard error.

### JSON

`-l`, `-s`, `-t`, `-r`, `-c` and `-d` print the processes they concern as an
array with one object per line:

```json
[
  {"id":1,"name":"web","state":"running","pid":1441,"restarts":2,"phase":"waiting","uptime":0,"lastExit":{"code":1},"stdout":"/home/me/.dpal/log/web-out.log","stderr":"/home/me/.dpal/log/web-err.log"}
]
```

- `state` is `running` or `stopped`; `phase` tells more: `running`, `stopped`,
  `stopping`, `waiting` for the next start after an exit, or `removing` when a
  reload has removed the process, but it has not ended yet.
- `uptime` is in seconds.
- `lastExit` is `null`, `{"code":N}`, `{"signal":N}`, or `{"error":"..."}` when
  the program could not be started.

Failures go to stderr, one object per line:
`{"error":"not_found","message":"Process not found: \"api\""}`.

## Configuration

### Working directory

Each control process has a working directory, which also tells commands where to
find it. It is the first of:

1. `-D, --dir`
2. `${DPAL_HOME}`
3. `.dpal` in the home directory (`${HOME}`, or `%USERPROFILE%` on Windows)

It contains the list of processes (`dpal.ini`) and their logs
(`log/NAME-out.log`, `log/NAME-err.log`; rotated ones end with `.0`, `.1`, and
so on). Only its owner can send commands.

### Lists of processes

```ini
; A comment has a line of its own.
[web]
App=/usr/bin/python3
Dir=/srv/www
Arg=python3
Arg=-m
Arg=http.server
Env=(Name=PYTHONUNBUFFERED,Value=1)
RestartSec=5
LogMaxSize=1048576
LogRotation=3
```

| Key           | Meaning                                                              |
| ------------- | -------------------------------------------------------------------- |
| `App`         | Program (required). Without a slash it is looked up on the `PATH`.   |
| `Dir`         | Directory it runs in (required).                                     |
| `Arg`         | One argument per line; the first is the name of the program (required). |
| `Env`         | One variable per line: `(Name=...,Value=...)`.                       |
| `Id`          | Wanted ID. The next free one is used when it is taken.               |
| `RestartSec`  | Seconds before an exited process is started again. Default: 0, but never more than one start per second. |
| `StopSec`     | Seconds a process gets to end before it is killed. See below.        |
| `LogMaxSize`  | Size in bytes at which logs are rotated. Default: 0, no limit.       |
| `LogRotation` | Rotated logs to keep. Default: 1.                                    |
| `MaxMemory`   | Stored, but not enforced yet.                                        |

### Reloading

Edit `dpal.ini`, look at what would happen, and apply it:

```bash
dpal --reload --dry-run
dpal --reload -a
```

Processes are matched by name:

| In the file                             | What happens                                        |
| --------------------------------------- | --------------------------------------------------- |
| Unchanged                               | It goes on, with the same PID.                      |
| Other `App`, `Dir`, `Arg` or `Env`      | It is changed, and restarted if it runs.            |
| Other limits, delays or log settings    | They apply at once, without a restart.              |
| New                                     | It is added, and started with `-a`.                 |
| Missing                                 | It is stopped, and removed once it has ended.       |

- The whole file is checked first. When something is wrong with it, nothing
  changes.
- **Processes that are not in the file are stopped**, including those added with
  `-c` or `-i` and not saved with `-p` yet. A control process started with
  `-i procs.ini` has its list there: use `dpal --reload -i procs.ini`.
- A process that ignores the stop is killed only if it has a `StopSec`.
- `Id` matters only to new processes; the others keep the one they have.
- With `-F json` and `csv`, each process comes with a `change`: `add`, `update`,
  `restart` or `remove`.

### Stopping

A stop sends SIGTERM to the process and to those it has started. By default the
control process then waits as long as it takes: killing a program that is in the
middle of something can do harm. With `StopSec` it kills what is left after that
many seconds.

On Windows a stop sends Ctrl-Break. Many programs cannot be asked to end there,
so `StopSec` is 10 by default.

A shutdown (`-k`) gives processes at least 16 seconds, or longer if their
`StopSec` says so. Those that still run afterwards are left behind.

## Library

```c
#include <dpal.h>
#include <stdio.h>

int
main (void)
{
  const DPChar *args[] = { "sleep", "5", NULL };
  DPSpec spec;
  dpSpecInit (&spec);
  spec.app = "sleep";
  spec.dir = ".";
  spec.args = args;

  DPManager *manager = dpInit (".");
  DPId id;
  if (!manager || dpAdd (manager, &spec, &id) != DP_OK
      || dpStart (manager, id) != DP_OK)
    {
      fprintf (stderr, "%s\n",
               manager ? dpError (manager)->message : "Cannot start");
      dpDestroy (manager);
      return 1;
    }

  while (dpRun (manager, -1))
    {
    }

  dpDestroy (manager);
  return 0;
}
```

```bash
cc example.c $(pkg-config --cflags --libs dpal)
```

`DPManager` runs processes within your program, `DPClient` talks to a control
process, and `DPTail` follows logs. The library never prints: functions return a
status, and `dpError()` has the details. Everything is described in
[`dpal.h`](src/lib/inc/dpal.h).

## Upgrading from 1.x

Lists of processes, logs, options and the rows of `-l` stay as they are.

- Before installing 2.0, stop the control process with the old version
  (`dpal -k`). The two versions cannot talk to each other.
- Usage errors exit with 2 instead of 1, a missing control process with 3, and
  an unknown process with 4.
- `dpal -v` prints one line, such as `dpal 2.0.0`, without the logo.
- Commands no longer say what they do, so the plain output of `-l` starts with
  the first process instead of `List all processes`.
- A stop reaches everything a process has started, not just the process itself.
- The library has a new interface.

## Contributing

Contributions are welcome — see [CONTRIBUTING.md](CONTRIBUTING.md). To report a
security issue, follow [SECURITY.md](SECURITY.md).

## License

This project is licensed under the [MIT License](LICENSE.txt).

## Contact

Project website: <https://lab.partoska.com/dpal>. You can contact the
author(s) via email at ask &lt;at&gt; partoska.com.

## Copyright

Copyright (C) 2024-2026 Fabrika Charvat s.r.o.
Developed by Partoska Laboratory team, &lt;<https://lab.partoska.com>&gt;
