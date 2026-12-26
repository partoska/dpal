#!/usr/bin/env bash

# Daemon Pal - Compact user-space tool/library for process management.
# Copyright (C) 2024 Fabrika Charvat s.r.o. All rights reserved.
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

# Short tour of the command line tool that also runs on Windows, in the bash of
# MSYS2 or Git.
#
# Usage: test_smoke.sh <path-to-dpal>

set -u

# The path may be relative, but the tests change directories.
DPAL="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/dpal-smoke-XXXXXX")"
DIR="${WORK}"
if command -v cygpath >/dev/null; then
    DIR="$(cygpath -m "${WORK}")"
fi

dpal() { "${DPAL}" -D "${DIR}" "$@"; }

cleanup() {
    dpal -k -w >/dev/null 2>&1
    rm -rf "${WORK}"
}
trap cleanup EXIT

# Runs a command that has to exit with a code and print a text.
check() {
    local name="$1" rc="$2" text="$3" out
    shift 3
    out="$(dpal "$@" 2>&1)"
    local got=$?
    if [ "${got}" -ne "${rc}" ]; then
        echo "FAIL: ${name}: exit code ${got}, expected ${rc}: ${out}"
        exit 1
    fi
    case "${out}" in
        *"${text}"*) echo "ok    ${name}" ;;
        *) echo "FAIL: ${name}: '${out}' does not contain '${text}'"; exit 1 ;;
    esac
}

cat >"${WORK}/jobs.ini" <<EOF
[echo]
App=bash
Dir=.
Arg=bash
Arg=-c
Arg=echo "hello \$WHO"; exec sleep 60
Env=(Name=WHO,Value=wörld)
StopSec=2

[idle]
App=sleep
Dir=.
Arg=sleep
Arg=60
StopSec=2
EOF

check "no control process" 3 "error: " -l -a
check "start in the background" 0 "" -C --detach -i "${DIR}/jobs.ini"
check "only one control process" 1 "error: " -C --detach
check "list" 0 '"name":"echo","state":"stopped"' -l -a -F json
check "start" 0 "Start all processes" -s -a -w
check "running" 0 '"phase":"running"' -l echo -F json
for _ in $(seq 50); do
    dpal -L echo --no-follow | grep -q hello && break
    sleep 0.1
done
check "log" 0 "echo | hello wörld" -L echo --no-follow
check "restart" 0 "" -r echo -w
check "restart is counted" 0 '"restarts":1' -l echo -F json
check "stop" 0 "" -t -a -w
check "stopped" 0 '"state":"stopped"' -l idle -F json
check "reload changes nothing" 0 "Nothing to change" --reload -i "${DIR}/jobs.ini"
check "delete" 0 "Delete process: idle" -d idle
check "missing process" 4 "not found" -s idle
check "persist" 0 "" -p
check "kill" 0 "" -k -w
check "gone" 3 "error: " -l -a
check "persisted list" 0 "" -C --detach
check "one" 0 "echo" -l -a -F one

echo "OK"
