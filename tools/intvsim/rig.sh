#!/usr/bin/env bash
# rig.sh -- the Intellivision client live: a private acrod, a fujinet-pc
# (the RS232 build) on BoIP, and jzIntv (the FujiNet-patched build) driven
# by intvsim.py, all in a namespace of their own (unshare -rnm: no network
# but its own, and no gamepads: a pad on the desk would play).
#
#   tools/intvsim/rig.sh SCRIPT OUTDIR
#
# ROM (default build/intv-rig/acro.rom, its .sym beside it: `make -C src/intv
# rig`, its default server 127.0.0.1:9917); DEVSET, acrod's flags for the dev
# rooms; NAME and ROOM, the lobby's appkeys (default INTV and dev1; empty:
# none); EXTRA, a command run in the namespace after the server; ALIAS, a
# host name that is this machine in there (a ROM built for production); LATE,
# seconds before the console is switched on; NOSERVER=1: no acrod.
# The default ROOM is reached through acrotap (9919), which keeps the screen the
# server's own model makes of what it sends, for the script's `check`; VIA, the
# port it passes on to (9917), such as badlink.py's 9918.
# LOBBY=1 (SCRIPT any): started from the FujiNet Lobby's ROM, by lobbyboot.py: a
# private lobby on 127.0.0.1:8096 where acrod lists its rooms. It needs
# LOBBYRIG, a folder with `lobbyd` (fujinet-lobby's server, built) and
# `lobby-intv/lobby.rom`, .sym and .lst (its intv client built for a lobby at
# 127.0.0.1:8096), and LOBBYSQL, the lobby's schema.
# ECS=1, PAL=1, RANDRAM=1, JZDISPLAY, JZAUDIO: intvsim.py's. WINDOW=1:
# jzIntv's window instead, to play. (After FujiNet Golf's.)
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-intv}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
JZDIR=${JZINTV_DIR:-$HOME/Workspace/jzintv-20200712-src}
NAME=${NAME-INTV}
ROOM=${ROOM-tcp://127.0.0.1:${TAPPED:-9919}/?table=dev1}
DEVSET=${DEVSET--write 25 -vote 20 -talk 8 -goal 12 -bots 4}
ROM=$(realpath "${ROM:-$HERE/build/intv-rig/acro.rom}")
BOIP=9995
mkdir -p "$RIG" "$OUT"
find "$OUT" -maxdepth 1 -type f -delete
( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod && go build -o "$RIG/acrotap" ./cmd/acrotap )

# FujiNet: a fresh folder (its SD with the appkeys, its config without the
# cloud sections, CONFIG off, BoIP on our port); the binary and its data
# stay where they are
FNDIR=$(mktemp -d "$RIG/fn.XXXXXX")
mkdir -p "$FNDIR/SD/FujiNet"
ln -s "$FNPC/data" "$FNDIR/data"
python3 - "$FNPC/fnconfig.ini" "$FNDIR/fnconfig.ini" "$BOIP" <<'PY'
import re, sys
out, section = [], ""
for line in open(sys.argv[1]).read().replace("\r", "").splitlines():
    head = re.match(r"\[(.*)\]", line)
    if head:
        section = head.group(1)
    if section in ("GoogleDrive", "S3", "OneDrive") or re.match(r"(Host|Mount)\d", section):
        continue
    if section == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if section == "BOIP" and line.startswith("host="):
        line = "host=127.0.0.1"
    if section == "BOIP" and line.startswith("port="):
        line = "port=" + sys.argv[3]
    if section == "BOIP" and line.startswith("enabled="):
        line = "enabled=1"
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
[ -n "$NAME" ] && printf '%s' "$NAME" > "$FNDIR/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$FNDIR/SD/FujiNet/00010115.key"
LOBBY=${LOBBY:-}
LOBBYRIG=${LOBBYRIG:-$HOME/Workspace/fujinet-ads/fujibarrage-intv/rig}
LOBBYSQL=${LOBBYSQL:-$HOME/Workspace/fujinet-lobby/server/lobby_schema.sql}
if [ -n "$LOBBY" ]; then
    mkdir -p "$FNDIR/SD/fujiacro/intv" "$FNDIR/lobby/db"
    cp "$ROM" "$FNDIR/SD/fujiacro/intv/acro.rom"
    sqlite3 -bail "$FNDIR/lobby/db/lobby.sqlite3" < "$LOBBYSQL"
fi

export LOBBY LOBBYRIG RIG OUT DEVSET BOIP HERE SCEN JZDIR ROM FNDIR FNPC
export EXTRA=${EXTRA:-} WINDOW=${WINDOW:-} LATE=${LATE:-} ALIAS=${ALIAS:-} NOSERVER=${NOSERVER:-} VIA=${VIA:-9917}
unshare -rnm bash -c '
    ip link set lo up
    if [ -n "$ALIAS" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    # no gamepads (SDL opens /dev/input and hidraw)
    mount -t tmpfs tmpfs /dev/input 2>/dev/null || true
    for pad in /dev/hidraw*; do [ -e "$pad" ] && mount --bind /dev/null "$pad" 2>/dev/null || true; done
    pids=
    trap "kill -9 \$pids 2>/dev/null; true" EXIT
    if [ -n "$LOBBY" ]; then
        ( cd "$FNDIR/lobby" && GIN_MODE=release exec "$LOBBYRIG/lobbyd" -srvaddr 127.0.0.1:8096 > "$RIG/lobbyd.log" 2>&1 ) & pids=$!
        for try in $(seq 40); do ss -ltn | grep -q ":8096 " && break; sleep 0.25; done
        export ACRO_LOBBY=http://127.0.0.1:8096/server ACRO_SERVER_URL=tcp://127.0.0.1:9919/
        export ACRO_CLIENT_INTV=tnfs://SD/fujiacro/intv/acro.rom
    fi
    if [ -z "$NOSERVER" ]; then
        "$RIG/acrod" -stream :9917 -seed 7 $DEVSET > "$OUT/server.log" 2>&1 &
        pids="$pids $!"
        for try in $(seq 40); do ss -ltn | grep -q ":9917 " && break; sleep 0.25; done
    fi
    ( cd "$FNDIR" && exec "$FNPC/fujinet" -u http://127.0.0.1:8001 > "$RIG/fujinet.log" 2>&1 ) &
    pids="$pids $!"
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & pids="$pids $!"; fi
    "$RIG/acrotap" -out "$OUT/tap.txt" 127.0.0.1:9919 127.0.0.1:$VIA > "$OUT/acrotap.log" 2>&1 & pids="$pids $!"
    for try in $(seq 40); do ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
    if [ -n "$LATE" ]; then sleep "$LATE"; fi
    if [ -n "$WINDOW" ]; then
        SDL_AUDIODRIVER=${SDL_AUDIODRIVER:-pulseaudio} "$JZDIR/bin/linux/jzintv" -z 3 -s0 \
            -e "$JZDIR/rom/exec.bin" -g "$JZDIR/rom/grom.bin" --fujinet=127.0.0.1:$BOIP "$ROM" > "$RIG/jzintv.log" 2>&1 || true
    elif [ -n "$LOBBY" ]; then
        JZINTV_DIR=$JZDIR FUJINET=127.0.0.1:$BOIP python3 -u "$HERE/tools/intvsim/lobbyboot.py" "$LOBBYRIG/lobby-intv" "$ROM" "$OUT"
    else
        code=0
        JZINTV_DIR=$JZDIR FUJINET=127.0.0.1:$BOIP python3 -u "$HERE/tools/intvsim/intvsim.py" "$ROM" "$SCEN" "$OUT" || code=$?
        echo "intvsim exit $code"
    fi
'
