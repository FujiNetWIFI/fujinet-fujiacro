#!/usr/bin/env bash
# rig.sh -- the H89 client live: a private acrod and fujinet-go-h89-desktop's
# headless H89, its FujiNet in process, in a network namespace of their own
# (unshare -rn), so nothing reaches the real server.
#
#   tools/h89sim/rig.sh SCRIPT OUTDIR
#
# H89_OS (cpm, hdos); DISK (default r2r/h89-OS/acro.h8d) and MAP; DEVSET, acrod's
# flags for the dev rooms; NAME and ROOM, the lobby's appkeys (default H89 and
# dev1; empty: none); EXTRA, a command run in the namespace after the server;
# ALIAS, a host name that is this machine in there (a disk built with
# SERVER=name:9917); SET, BOOT, RUN, FN0: h89sim.py.
# The machine is a copy of the desktop's core changed to be as the real one
# where the desktop's is kinder or slower (pace/mkrunner.sh, built once): the
# card hands bytes over at a real ESP32's pace, and the console's 8250
# interrupts and keeps its divisor's time. STOCK=1: the desktop's own.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-h89}")
export NAME=${NAME-H89} ROOM=${ROOM-tcp://127.0.0.1:9917/?table=dev1}
export H89_OS=${H89_OS:-cpm} H89_RIG=${H89_RIG:-$HOME/Workspace/fujinet-go-h89-desktop-main}
DEVSET=${DEVSET--write 25 -vote 20 -talk 8 -goal 12 -bots 4}
DISK=${DISK:-$HERE/r2r/h89-$H89_OS/acro.h8d}
MAP=${MAP:-$HERE/r2r/h89-$H89_OS/acro.map}
mkdir -p "$RIG" "$OUT"
find "$OUT" -maxdepth 1 -type f -delete
( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod )
cp "$DISK" "$RIG/acro.h8d"; cp "$MAP" "$RIG/acro.map"
if [ -z "${STOCK:-}" ]; then
    export RUNNER="$HERE/build/rig-h89-pace/h89_session_run" H89_CARD_ESP32_PACE=1 H89_UART_REAL=1
    export FUJINET_LIB_DIR="$H89_RIG/tools/fujinet/work/out"
    [ -x "$RUNNER" ] || "$HERE/tools/h89sim/pace/mkrunner.sh"
fi
export RIG OUT HERE SCEN DEVSET EXTRA ALIAS
unshare -rn ${ALIAS:+-m} bash -c '
    ip link set lo up
    if [ -n "${ALIAS:-}" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    "$RIG/acrod" -stream :9917 -seed 7 $DEVSET > "$OUT/server.log" 2>&1 &
    pids=$!
    trap "kill \$pids 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9917 " && break; sleep 0.25; done
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & pids="$pids $!"; fi
    env -u WAYLAND_DISPLAY -u DISPLAY SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        python3 -u "$HERE/tools/h89sim/h89sim.py" "$RIG/acro.h8d" "$RIG/acro.map" "$SCEN" "$OUT" &
    emu=$!
    pids="$pids $emu"
    code=0; wait $emu || code=$?
    echo "h89sim exit $code"
'
python3 "$HERE/tools/h89sim/text.py" "$OUT"
