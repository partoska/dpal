#!/bin/bash
#
# Daemon Pal - Compact user-space tool/library for process management.
# Copyright (C) 2024-2026 Fabrika Charvat s.r.o.
# Developed by Partoska Laboratory team, <https://lab.partoska.com>
#
# MIT License
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.
#
# You can contact the author(s) via email at ask <at> partoska.com.
#

# End-to-end test of the command line tool: output formats, exit codes, and
# what becomes of processes. Runs control processes in temporary working
# directories and drives them with the given dpal binary.
#
# Usage: test_cli.sh <path-to-dpal>

# The path may be relative, but the tests change directories.
DPAL="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
BASE="$(mktemp -d "${TMPDIR:-/tmp}/dpal-cli-XXXXXX")"
WORK="${BASE}/main"
mkdir "${WORK}"

# Every control process is found by its working directory below BASE.
cleanup() {
    for lock in "${BASE}"/*/dpal.sock "${BASE}"/*/*/dpal.sock; do
        [ -e "${lock}" ] && "${DPAL}" -D "$(dirname "${lock}")" -k -w --timeout 20 >/dev/null 2>&1
    done
    rm -rf "${BASE}"
}
trap cleanup EXIT

fail() {
    echo "FAIL: $1"
    if [ -f "${WORK}/ctrl.log" ]; then
        echo "Control process log:"
        cat "${WORK}/ctrl.log"
    fi
    exit 1
}

# Runs a command and stores its exit code, stdout, and stderr.
run() {
    "${DPAL}" -D "${WORK}" "$@" >"${BASE}/out" 2>"${BASE}/err"
    RC=$?
    OUT="$(cat "${BASE}/out")"
    ERR="$(cat "${BASE}/err")"
}

expect() {
    local name="$1" rc="$2" out="$3"
    if [ "${RC}" -ne "${rc}" ]; then
        fail "${name}: exit code ${RC}, expected ${rc} (stderr: ${ERR})"
    fi
    if [ "${OUT}" != "${out}" ]; then
        printf 'Expected:\n%s\nActual:\n%s\n' "${out}" "${OUT}"
        fail "${name}: unexpected output"
    fi
}

expect_in() {
    local name="$1" text="$2" part="$3"
    case "${text}" in
        *"${part}"*) ;;
        *) fail "${name}: '${text}' does not contain '${part}'" ;;
    esac
}

expect_usage() {
    local name="$1" message="$2"
    expect "${name}" 2 ""
    expect_in "${name}" "${ERR}" "error: ${message}"
    expect_in "${name}" "${ERR}" "Usage: ${DPAL} -h"
}

# Waits up to 10 seconds until a command succeeds.
await() {
    local name="$1"
    shift
    for _ in $(seq 100); do
        "$@" >/dev/null 2>&1 && return
        sleep 0.1
    done
    fail "${name}: waited too long"
}

alive() { kill -0 "$1" 2>/dev/null; }
gone() { ! alive "$1"; }

section() { echo "ok    $1"; }

# --- Arguments -------------------------------------------------------------

run -l -a -F xml
expect_usage "unknown format" "Invalid output format"
run -l -a --format JSON
expect_usage "format is case sensitive" "Invalid output format"
run -L -a -F json
expect_usage "format with log" "Option --format cannot be used with --log"
run
expect_usage "no command" "Missing command"
run -l -s web
expect_usage "two commands" "Too many commands"
run -l
expect_usage "no target" "No processes specified"
run -l -a web
expect_usage "target with all" "Unexpected processes"
run -c
expect_usage "nothing to create" "Missing process definition"
run -l -a -n 5
expect_usage "lines without log" "Options --lines and --no-follow require"
run -L -a -n x
expect_usage "invalid lines" "Invalid number of lines"
run -l -a -w
expect_usage "wait with list" "Option --wait requires"
run -t web --timeout 5
expect_usage "timeout without wait" "Option --timeout requires --wait"
run --detach -l -a
expect_usage "detach without control" "Option --detach requires --control"
run --dry-run -l -a
expect_usage "dry run without reload" "Option --dry-run requires --reload"
run --reload -e x
expect_usage "reload and export" "Too many commands"
run --reload web
expect_usage "reload with target" "Unexpected processes"
run --nonsense
expect_usage "unknown option" "Unknown argument(s)"
VERSION="$("${DPAL}" --version)"
case "${VERSION}" in
    "dpal "[0-9]*.[0-9]*.[0-9]*) ;;
    *) fail "version: ${VERSION}" ;;
esac
for OPTION in -V -v --vers; do
    run "${OPTION}"
    expect "version with ${OPTION}" 0 "${VERSION}"
done
BANNER="Daemon Pal v${VERSION#dpal }, <https://lab.partoska.com/dpal>
Copyright (C) 2024-2026 Fabrika Charvat s.r.o.
Licensed under the MIT License."
run -h
[ "${RC}" -eq 0 ] || fail "help"
expect_in "help" "${OUT}" "--timeout"
expect_in "help banner" "${OUT}" "${BANNER}"
section "arguments"

# --- No control process ----------------------------------------------------

run -l -a
expect "offline" 3 ""
expect_in "offline" "${ERR}" "error: "
run -l -a -F json
expect "offline json" 3 ""
expect_in "offline json" "${ERR}" '{"error":"offline","message":"'
section "no control process"

# --- Control process in the background -------------------------------------

run -C --detach
[ "${RC}" -eq 0 ] || fail "detach: ${ERR}"
case "${OUT}" in *"Licensed under"*) fail "detach prints the banner" ;; esac
run -l -a -F one
expect "commands work right after --detach" 0 ""
run -C --detach
[ "${RC}" -eq 1 ] || fail "second control process: exit code ${RC}"
expect_in "second control process" "${ERR}" "error: "
section "detach"

# --- Formats ---------------------------------------------------------------

# Two stopped processes keep the output deterministic (no PIDs).
run -c /bin/sleep 100
expect "create sleep" 0 "Create process"
run -c /bin/sleep 200
expect "create sleep-1" 0 "Create process"

ROW1='   1: sleep            STOPPED  [     -1 ]        0 ↻'
ROW2='   2: sleep-1          STOPPED  [     -1 ]        0 ↻'
LOGS="${WORK}/log"

# Prints the JSON of a process that was never started.
json() {
    printf '  {"id":%d,"name":"%s","state":"stopped","pid":-1,"restarts":0,' "$1" "$2"
    printf '"phase":"stopped","uptime":0,"lastExit":null,'
    printf '"stdout":"%s/%s-out.log","stderr":"%s/%s-err.log"}' "${LOGS}" "$2" "${LOGS}" "$2"
}

run -l -a
expect "plain (default)" 0 "List all processes
${ROW1}
${ROW2}"

run -l -a --format plain
expect "plain (explicit)" 0 "List all processes
${ROW1}
${ROW2}"

run -l -a -F json
expect "json" 0 "[
$(json 1 sleep),
$(json 2 sleep-1)
]"

run -l -a --format=csv
expect "csv" 0 'id,name,state,pid,restarts
1,"sleep",stopped,-1,0
2,"sleep-1",stopped,-1,0'

run -l -a --format one
expect "one" 0 'sleep
sleep-1'

# Targets by name and ID print no status lines in the machine formats.
run -l sleep-1 1 -F csv
expect "csv targets" 0 'id,name,state,pid,restarts
2,"sleep-1",stopped,-1,0
1,"sleep",stopped,-1,0'

run -F json -l 2
expect "format before list" 0 "[
$(json 2 sleep-1)
]"

run -l sleep-1
expect "plain target" 0 "List process: sleep-1
${ROW2}"

# A missing target fails, but the output stays well-formed.
run -l nope sleep -F json
expect "json missing target" 4 "[
$(json 1 sleep)
]"
expect_in "json missing target" "${ERR}" '{"error":"not_found","message":"Process not found'

run -l nope -F json
expect "json only missing target" 4 '[
]'
run -l nope -F csv
expect "csv only missing target" 4 'id,name,state,pid,restarts'
run -l ""
expect "empty target" 4 'List process: '

run -s sleep -F json
[ "${RC}" -eq 0 ] || fail "start json: ${ERR}"
expect_in "start json" "${OUT}" '"name":"sleep","state":"running","pid":'
run -t sleep -w
expect "stop and wait" 0 "Stop process: sleep"
run -l sleep -F json
expect_in "last exit" "${OUT}" '"phase":"stopped","uptime":0,"lastExit":{"signal":15}'

# The names printed by "one" are valid targets.
run -d $("${DPAL}" -D "${WORK}" -l -a -F one)
expect "delete via one" 0 "Delete process: sleep
Delete process: sleep-1"

run -l -a -F json
expect "json empty" 0 '[
]'
section "formats"

# --- Failures to start -----------------------------------------------------

cat >"${BASE}/jobs.ini" <<EOF
[gone]
App=/no/such/program
Dir=.
Arg=gone
RestartSec=60

[patient]
App=/bin/sh
Dir=.
Arg=sh
Arg=-c
Arg=trap '' TERM; echo \$\$; while :; do sleep 0.2; done

[strict]
App=/bin/sh
Dir=.
Arg=sh
Arg=-c
Arg=trap '' TERM; echo \$\$; while :; do sleep 0.2; done
StopSec=1

[family]
App=/bin/sh
Dir=.
Arg=sh
Arg=-c
Arg=sleep 300 & echo \$!; wait
EOF
run -i "${BASE}/jobs.ini"
expect "import" 0 "Importing from file: ${BASE}/jobs.ini"

run -s gone
expect "missing program" 1 "Start process: gone"
expect_in "missing program" "${ERR}" "Cannot run /no/such/program"
run -l gone -F json
expect_in "missing program is explained" "${OUT}" '"lastExit":{"error":"Cannot run /no/such/program'
run -t gone
expect "stop waiting" 0 "Stop process: gone"
section "failures to start"

# --- Termination -----------------------------------------------------------

# The first line of a log, once it is there.
logged() {
    await "$1 has started" grep -q . "${WORK}/log/$1-out.log"
    head -n 1 "${WORK}/log/$1-out.log"
}

run -s patient strict family
[ "${RC}" -eq 0 ] || fail "start: ${ERR}"
PATIENT="$(logged patient)"
STRICT="$(logged strict)"
CHILD="$(logged family)"

run -t strict -w --timeout 5
expect "StopSec ends a process that ignores the stop" 0 "Stop process: strict"
gone "${STRICT}" || fail "StopSec: still running"
run -l strict -F json
expect_in "StopSec kills" "${OUT}" '"lastExit":{"signal":9}'

run -t patient -w --timeout 2
expect "no StopSec: never killed" 5 "Stop process: patient"
alive "${PATIENT}" || fail "a process without StopSec was killed"
run -l patient -F json
expect_in "no StopSec: stopping" "${OUT}" '"phase":"stopping"'
kill -9 "${PATIENT}"

run -t family -w
expect "stop family" 0 "Stop process: family"
await "a stop reaches children" gone "${CHILD}"
section "termination"

# --- Reload ----------------------------------------------------------------

# Appends a process that sleeps to the list.
job() { printf '[%s]\nApp=/bin/sleep\nDir=.\nArg=sleep\nArg=%s\n%s\n' "$1" "$2" "${3:-}"; }
MAIN="${WORK}"
WORK="${BASE}/reload"
mkdir "${WORK}"
{ job keep 300; job tune 300; job edit 300; job drop 300; } >"${WORK}/dpal.ini"
run -C -a --detach
[ "${RC}" -eq 0 ] || fail "reload: ${ERR}"
run --reload
expect "reload of the same list" 0 "Reloading process list
Nothing to change"
pid() { "${DPAL}" -D "${WORK}" -l "$1" -F csv | sed 1d | cut -d, -f4; }
KEEP="$(pid keep)"; TUNE="$(pid tune)"; EDIT="$(pid edit)"; DROP="$(pid drop)"

{ job keep 300; job tune 300 RestartSec=3; job edit 400; job more 300; } >"${WORK}/dpal.ini"
run --reload --dry-run
expect "dry run" 0 "Reloading process list
Would add process: more
Would remove process: drop
Would update process: tune
Would restart process: edit"
run --reload --dry-run -F csv
expect "dry run csv" 0 "id,name,state,pid,restarts,change
4,\"more\",stopped,-1,0,add
3,\"drop\",running,${DROP},0,remove
1,\"tune\",running,${TUNE},0,update
2,\"edit\",running,${EDIT},0,restart"
run -l -a -F one
expect "dry run changes nothing" 0 "keep
tune
edit
drop"
[ "$(pid edit)" = "${EDIT}" ] || fail "dry run has restarted a process"

run --reload -a
expect "reload" 0 "Reloading process list
Add process: more
Remove process: drop
Update process: tune
Restart process: edit"
await "reload removes" gone "${DROP}"
await "reload restarts" gone "${EDIT}"
[ "$(pid keep) $(pid tune)" = "${KEEP} ${TUNE}" ] || fail "reload has restarted too much"
[ "$(pid more)" -gt 0 ] || fail "reload -a has not started a new process"
run -l -a -F one
expect "reloaded list" 0 "keep
tune
edit
more"

job lone 300 'LogMaxSize=x
Broken' >"${BASE}/other.ini"
run --reload -i "${BASE}/other.ini" -F json
expect "reload of a broken list" 1 '[
]'
expect_in "reload of a broken list" "${ERR}" '{"error":"syntax",'
[ "$(pid keep)" = "${KEEP}" ] || fail "a broken list has changed something"

printf '[lone]\nApp=/no/such\nDir=.\nArg=x\nRestartSec=60\n' >"${BASE}/other.ini"
run -i "${BASE}/other.ini" --reload -a -F json
[ "${RC}" -eq 1 ] || fail "reload with a missing program: exit code ${RC}"
expect_in "reload json" "${OUT}" '"name":"lone","state":"running","pid":-1,'
expect_in "reload json" "${OUT}" '"change":"add"}'
expect_in "reload with a missing program" "${ERR}" '{"error":"start","message":"lone: Cannot run /no/such'
await "reload removes all others" gone "${KEEP}"

# One that ignores the stop stays until it ends, and is not started again.
cat >"${WORK}/dpal.ini" <<EOF
[patient]
App=/bin/sh
Dir=.
Arg=sh
Arg=-c
Arg=trap '' TERM; echo \$\$; while :; do sleep 0.2; done
EOF
run --reload -a -F one
[ "${RC}" -eq 0 ] || fail "reload: ${ERR}"
await "patient has started" grep -q . "${WORK}/log/patient-out.log"
PATIENT="$(pid patient)"
: >"${WORK}/dpal.ini"
run --reload
expect "reload of an empty list" 0 "Reloading process list
Remove process: patient"
run -l -a -F json
expect_in "removing" "${OUT}" '"state":"running","pid":'"${PATIENT}"',"restarts":0,"phase":"removing"'
run -s -a
expect "start all skips it" 0 "Start all processes"
run -s patient
expect "start of one being removed" 1 "Start process: patient"
alive "${PATIENT}" || fail "a process without StopSec was killed by a reload"
"${DPAL}" -D "${WORK}" -t patient -w --timeout 10 >"${BASE}/wait" 2>&1 &
WAITER=$!
sleep 0.3
kill -9 "${PATIENT}"
wait "${WAITER}" || fail "wait for one being removed: $(cat "${BASE}/wait")"
run -l -a -F one
expect "all removed" 0 ""
rm "${WORK}/dpal.ini"
run --reload
[ "${RC}" -eq 1 ] || fail "reload of a missing list: exit code ${RC}"
run -k -w
expect "reload: kill" 0 "Shutting down control process"
WORK="${MAIN}"
section "reload"

# --- Many clients at once --------------------------------------------------

PIDS=""
for i in $(seq 20); do
    "${DPAL}" -D "${WORK}" -l -a -F one >"${BASE}/many.${i}" 2>&1 &
    PIDS="${PIDS} $!"
done
for pid in ${PIDS}; do
    wait "${pid}" || fail "one of many clients failed"
done
for i in $(seq 20); do
    [ "$(wc -l <"${BASE}/many.${i}")" -eq 4 ] || fail "one of many clients got a wrong list"
done
section "many clients at once"

# --- Logs ------------------------------------------------------------------

run -L gone family -n 1 --no-follow
expect "log" 0 "family | ${CHILD}"
run -L nope --no-follow
expect "log of a missing process" 4 ""
section "logs"

run -k -w
expect "kill and wait" 0 "Shutting down control process"
run -l -a
expect "kill has waited" 3 ""
section "kill"

# --- After a crash ---------------------------------------------------------

rss() {
    ps -o rss= -p "$1" 2>/dev/null | tr -d ' '
}

/bin/sleep 100 &
IDLE=$!
"${DPAL}" -C -D "${WORK}" >"${WORK}/ctrl.log" 2>&1 &
CTRL=$!
await "control process" "${DPAL}" -D "${WORK}" -l -a
RSS="$(rss "${CTRL}")"
# Compared with a program that does nothing: under QEMU, as in the build for
# ARMv6, the memory of a process includes the emulator.
IDLE_RSS="$(rss "${IDLE}")"
kill "${IDLE}"
wait "${IDLE}" 2>/dev/null
# Sanitizers need a lot of memory of their own.
if [ -n "${RSS}" ] && [ -n "${IDLE_RSS}" ] && ! grep -q __asan_init "${DPAL}"; then
    [ "$((RSS - IDLE_RSS))" -lt 2048 ] ||
        fail "the control process takes ${RSS} KB of memory, sleep ${IDLE_RSS} KB"
    section "memory: ${RSS} KB, sleep ${IDLE_RSS} KB"
fi
kill -9 "${CTRL}"
wait "${CTRL}" 2>/dev/null
run -l -a
expect "crashed control process" 3 ""
run -C --detach
[ "${RC}" -eq 0 ] || fail "start after a crash: ${ERR}"
run -k -w
expect "kill after a crash" 0 "Shutting down control process"
section "crash recovery"

# --- Long working directory ------------------------------------------------

# Longer than a socket address.
WORK="${BASE}/$(printf 'x%.0s' $(seq 150))"
mkdir "${WORK}"
run -C --detach
[ "${RC}" -eq 0 ] || fail "long path: ${ERR}"
run -l -a -F csv
expect "long path" 0 "id,name,state,pid,restarts"
run -k -w
expect "long path: kill" 0 "Shutting down control process"
section "long working directory"

echo "OK"
