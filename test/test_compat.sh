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

# What dpal 1.4.2 did and later versions must keep doing: the INI format, the
# placement and rotation of logs, the environment of a process, and the
# commands scripts rely on. It passes against the 1.4.2 executable too:
#
#   sh test/test_compat.sh /path/to/dpal

# The path may be relative, but the tests change directories.
DPAL="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
PART="$2"

# The parts are independent, so they run at the same time.
if [ -z "${PART}" ]; then
    OUT="$(mktemp -d "${TMPDIR:-/tmp}/dpal-compat-XXXXXX")"
    PIDS=""
    for part in ini reject process create; do
        bash "$0" "${DPAL}" "${part}" >"${OUT}/${part}" 2>&1 &
        PIDS="${PIDS} $!"
    done
    FAILED=0
    for pid in ${PIDS}; do
        wait "${pid}" || FAILED=1
    done
    cat "${OUT}/ini" "${OUT}/reject" "${OUT}/process" "${OUT}/create"
    rm -rf "${OUT}"
    exit "${FAILED}"
fi

WORK="$(cd "$(mktemp -d "${TMPDIR:-/tmp}/dpal-compat-XXXXXX")" && pwd -P)"
HOME_DIR="${WORK}/home"
CTRL=""
FAILED=0

cleanup() {
    if [ -n "${CTRL}" ]; then
        "${DPAL}" -D "${HOME_DIR}" -k >/dev/null 2>&1 || kill "${CTRL}" 2>/dev/null
        wait "${CTRL}" 2>/dev/null
    fi
    rm -rf "${WORK}"
}
trap cleanup EXIT

# Starts the control process with the given options and waits for it.
control() {
    "${DPAL}" --control --dir "${HOME_DIR}" "$@" >"${WORK}/ctrl.log" 2>&1 &
    CTRL=$!
    for _ in 1 2 3 4 5 6 7 8 9 10; do
        dpal -l -a && return
        sleep 0.3
    done
}

dpal() {
    "${DPAL}" -D "${HOME_DIR}" "$@" >"${WORK}/out" 2>"${WORK}/err"
}

check() {
    if [ "$2" = "$3" ]; then
        echo "ok    $1"
    else
        echo "FAIL  $1"
        printf 'expected:\n%s\nactual:\n%s\n' "$3" "$2"
        FAILED=1
    fi
}

# Runs a command of dpal and checks whether it succeeds.
succeeds() {
    local name="$1"
    shift
    if dpal "$@"; then RC=0; else RC=fail; fi
    check "${name}" "${RC}" 0
}

fails() {
    local name="$1"
    shift
    if dpal "$@"; then RC=0; else RC=fail; fi
    check "${name}" "${RC}" fail
}

# Waits until a file holds a line, for at most 5 seconds.
await() {
    for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25; do
        grep -q "$2" "$1" 2>/dev/null && return 0
        sleep 0.2
    done
    return 1
}

exported() {
    rm -f "${WORK}/export.ini"
    dpal -e "${WORK}/export.ini"
    # The first line names the version.
    sed 1d "${WORK}/export.ini"
}

mkdir "${HOME_DIR}" "${WORK}/app"

part_ini() {
# The control process starts from a list given with --ini.
cat >"${WORK}/start.ini" <<'INI'
; Comments start with a semicolon,
# or a hash.

[full]
Id=5
App=/bin/sleep
Dir=/tmp
Arg=sleep
Arg=100
Env=(Name=PLAIN,Value=text)
Env=(Name=TRICKY,Value=a=b,c (d))
Env=(Name=EMPTY,Value=)
MaxMemory=1048576
LogMaxSize=2048
LogRotation=3
RestartSec=9

[clash]
Id=5
App=sleep
Dir=/tmp
Arg=sleep
Arg=100

[zero]
App=/bin/sleep
Dir=/tmp
Arg=sleep
Arg= spaces stay 
LogMaxSize=64kB
LogRotation=1
Unknown=ignored

[Short_name-2]
A=/bin/sleep
D=/tmp
Arg=sleep
Arg=100
L=77
R=3
INI
control --ini "${WORK}/start.ini" --force
check "list is reformatted, defaults left out" "$(exported)" \
"; More info at <https://lab.partoska.com/dpal>

[zero]
Id=0
App=/bin/sleep
Dir=/tmp
Arg=sleep
Arg= spaces stay 
LogMaxSize=64

[Short_name-2]
Id=1
App=/bin/sleep
Dir=/tmp
Arg=sleep
Arg=100
LogMaxSize=77
RestartSec=3

[full]
Id=5
App=/bin/sleep
Dir=/tmp
Arg=sleep
Arg=100
Env=(Name=PLAIN,Value=text)
Env=(Name=TRICKY,Value=a=b,c (d))
Env=(Name=EMPTY,Value=)
MaxMemory=1048576
LogMaxSize=2048
LogRotation=3
RestartSec=9

[clash]
Id=6
App=sleep
Dir=/tmp
Arg=sleep
Arg=100"

# An error in the file fails the import, but earlier sections stay.
printf '[kept]\nId=9\nApp=/bin/ls\nDir=/tmp\nArg=x\n[y]\nApp\n' >"${WORK}/bad.ini"
fails "error after a good section" -i "${WORK}/bad.ini"
succeeds "sections before an error stay" -l kept
succeeds "delete by id" -d 9
fails "deleted" -l kept
}

# Starts a control process from a malformed list: one each, because 1.4.2
# imports nothing anymore after a failure.
bad() {
    local dir="${WORK}/bad$((++BAD))"
    mkdir "${dir}"
    printf '%b' "$2" >"${dir}/bad.ini"
    if "${DPAL}" -C -D "${dir}" -i "${dir}/bad.ini" >/dev/null 2>&1; then
        check "rejected: $1" accepted rejected
    else
        check "rejected: $1" rejected rejected
    fi
}

part_reject() {
BAD=0
bad "no App" '[x]\nDir=/tmp\nArg=x\n'
bad "no Dir" '[x]\nApp=/bin/ls\nArg=x\n'
bad "no Arg" '[x]\nApp=/bin/ls\nDir=/tmp\n'
bad "empty value" '[x]\nApp=\nDir=/tmp\nArg=x\n'
bad "no delimiter" '[x]\nApp\n'
bad "open section" '[x\nApp=/bin/ls\nDir=/tmp\nArg=x\n'
bad "name with a space" '[x y]\nApp=/bin/ls\nDir=/tmp\nArg=x\n'
bad "name starting with a digit" '[1x]\nApp=/bin/ls\nDir=/tmp\nArg=x\n'
bad "malformed Env" '[x]\nApp=/bin/ls\nDir=/tmp\nArg=x\nEnv=A=B\n'
bad "too many rotations" '[x]\nApp=/bin/ls\nDir=/tmp\nArg=x\nLogRotation=256\n'
bad "line of blanks" '[x]\nApp=/bin/ls\nDir=/tmp\nArg=x\n  \n'
bad "taken name" '[x]\nApp=/bin/ls\nDir=/tmp\nArg=x\n[x]\nApp=/bin/ls\nDir=/tmp\nArg=x\n'
if "${DPAL}" -C -D "${HOME_DIR}" -i "${WORK}/nope.ini" >/dev/null 2>&1; then RC=0; else RC=fail; fi
check "rejected: missing file" "${RC}" fail
}

part_process() {
cat >"${WORK}/app/show" <<'SH'
#!/bin/sh
echo "dir=$(pwd -P) zero=$0 args=$* var=${VAR}"
echo "complaint" >&2
read -r line
echo "stdin ended"
sleep 100
SH
chmod +x "${WORK}/app/show"
mkdir "${HOME_DIR}/sub"
cat >"${WORK}/run.ini" <<INI
[show]
Id=20
App=./show
Dir=${WORK}/app
Arg=ignored
Arg=one two
Arg=\$HOME
Env=(Name=VAR,Value=value)

[path]
Id=21
App=show
Dir=/tmp
Arg=show
Env=(Name=PATH,Value=${WORK}/app:/bin:/usr/bin)

[relative]
Id=22
App=/bin/pwd
Dir=sub
Arg=pwd
RestartSec=60

[rotate]
Id=23
App=/bin/sh
Dir=/tmp
Arg=sh
Arg=-c
Arg=printf 0123456789abcdefghijklmnopqrstuvwxyz; sleep 100
LogMaxSize=10
LogRotation=2

[bare]
Id=24
App=/bin/sh
Dir=/tmp
Arg=sh
Arg=-c
Arg=printf 0123456789abcdefghijklmnopqrstuvwxyz; sleep 100
LogMaxSize=10
LogRotation=0
INI
control
succeeds "import" -i "${WORK}/run.ini"

LOGS="${HOME_DIR}/log"
mkdir -p "${LOGS}"
echo "stale" >"${LOGS}/show-out.log.7"
echo "earlier" >"${LOGS}/show-out.log"
succeeds "start by name and id" -s show 21 relative rotate bare
await "${LOGS}/show-out.log" "dir="
await "${LOGS}/path-out.log" "dir="
await "${LOGS}/relative-out.log" "sub"
await "${LOGS}/show-err.log" "complaint"
await "${LOGS}/rotate-out.log" "uvwxyz"
await "${LOGS}/bare-out.log" "uvwxyz"

check "log is appended; directory, arguments, environment" \
    "$(cat "${LOGS}/show-out.log")" \
    "earlier
dir=${WORK}/app zero=./show args=one two \$HOME var=value"
check "stderr has a log of its own" "$(cat "${LOGS}/show-err.log")" "complaint"
check "stale rotations are removed" "$(ls "${LOGS}" | grep show)" \
    "show-err.log
show-out.log"
check "App is looked up on the PATH of Env" \
    "$(sed 's/ zero.*//' "${LOGS}/path-out.log")" "dir=$(cd /tmp && pwd -P)"
check "relative Dir starts at the working directory" \
    "$(head -1 "${LOGS}/relative-out.log")" "${HOME_DIR}/sub"
check "rotation keeps LogRotation files of LogMaxSize bytes" \
    "$(cd "${LOGS}" && for f in rotate-out.log*; do echo "$f $(cat "$f")"; done)" \
    "rotate-out.log uvwxyz
rotate-out.log.0 klmnopqrst
rotate-out.log.1 abcdefghij"
check "no rotation keeps the newest part" \
    "$(cd "${LOGS}" && for f in bare-out.log*; do echo "$f $(cat "$f")"; done)" \
    "bare-out.log uvwxyz"
check "logs are private" "$(ls -l "${LOGS}/path-out.log" | cut -c1-10)" "-rw-------"

dpal -l show relative -F csv
check "waiting for a restart counts as running" \
    "$(sed 's/,[1-9][0-9]*,\([0-9]*\)$/,PID,\1/' "${WORK}/out")" \
    'id,name,state,pid,restarts
20,"show",running,PID,0
22,"relative",running,-1,0'

fails "a running process cannot be deleted" -d show
succeeds "start of a running process is no error" -s show
dpal -l show -F csv
PID="$(sed -n '2s/.*running,\([0-9]*\),.*/\1/p' "${WORK}/out")"
succeeds "restart" -r show
for _ in 1 2 3 4 5 6 7 8 9 10; do
    dpal -l show -F csv
    NEW="$(sed -n '2s/.*running,\([0-9]*\),1$/\1/p' "${WORK}/out")"
    [ -n "${NEW}" ] && break
    sleep 0.3
done
check "restart changes the PID and is counted" \
    "$([ -n "${NEW}" ] && [ "${NEW}" != "${PID}" ] && echo yes)" "yes"

fails "one of several targets is missing" -t show nope path
for _ in 1 2 3 4 5 6 7 8 9 10; do
    dpal -l show path -F csv
    grep -q running "${WORK}/out" || break
    sleep 0.3
done
check "the other targets are stopped" "$(sed 1d "${WORK}/out")" \
    '20,"show",stopped,-1,1
21,"path",stopped,-1,0'
}

part_create() {
control
cd "${WORK}/app" || exit 1
succeeds "create" -c ./9lives.sh -x "two words"
cd / || exit 1
check "created: name from the file, next id, current directory" \
    "$(exported | sed -n '/^\[plives_sh\]/,$p')" \
    "[plives_sh]
Id=1
App=./9lives.sh
Dir=${WORK}/app
Arg=9lives.sh
Arg=-x
Arg=two words"

succeeds "persist" -p
check "list is persisted in dpal.ini" \
    "$(sed 1d "${HOME_DIR}/dpal.ini")" "$(exported)"
succeeds "kill" --kill
for _ in $(seq 200); do
    kill -0 "${CTRL}" 2>/dev/null || break
    sleep 0.1
done
kill "${CTRL}" 2>/dev/null
wait "${CTRL}"
check "the control process exits with 0" "$?" 0
CTRL=""
fails "no control process" -l -a

control
# 1.x also says what it does.
check "dpal.ini is loaded without --ini, nothing starts" \
    "$(sed '/^List all processes$/d' "${WORK}/out")" "$(printf '%4d: %-16s %-8s [ %6d ] %8d ↻' 1 plives_sh STOPPED -1 0)"
}

"part_${PART}"
[ "${FAILED}" -eq 0 ] && echo "OK ${PART}"
exit "${FAILED}"
