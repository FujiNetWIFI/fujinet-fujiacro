#!/usr/bin/env bash
# rig.sh -- the Odyssey 2 client live: a private acrod, a fujinet-pc (the
# RS232 build) on BoIP, and MAME's Odyssey 2 with the FujiNet cart, or FujiNet
# Go Odyssey 2's core (O2SIM_GO=1), driven by tools/o2sim/o2sim.py, all in a
# namespace of their own (unshare -rnm: no network but its own, no gamepads).
#
#   tools/o2rig/rig.sh SCENARIO OUTDIR
#
# ROM (default build/o2-rig/acro.bin, its listings beside it: `DEFSRV=
# 127.0.0.1:9919 OUT=build/o2-rig R2R=build/o2-rig src/o2/build.sh`); DEVSET,
# acrod's flags for the dev rooms (QUICK=1: short phases); NAME and ROOM, the lobby's appkeys (default
# ODY and dev1; empty: none); EXTRA, a command run in the namespace after the
# server; ALIAS, a host name that is this machine in there (an image built for
# production); NOSERVER=1: no acrod. CONFIG=1: the cart boots FujiNet's CONFIG
# (CONFIGBIN) instead, and our image is on the SD card.
# The default ROOM is reached through acrotap (9919), which keeps the screen
# the server's own model makes of what it sends, for the scenario's `check`;
# VIA, the port it passes on to (9917), such as badlink.py's 9918.
# O2SIM_* pass through (O2SIM_MACHINE=videopac: PAL). Never the production
# server.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-o2}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
NAME=${NAME-ODY}
ROOM=${ROOM-tcp://127.0.0.1:${TAPPED:-9919}/?table=dev1}
[ -z "${QUICK:-}" ] || DEVSET=${DEVSET--write 12 -vote 10 -talk 5 -goal 6 -bots 4}
DEVSET=${DEVSET--write 25 -vote 20 -talk 8 -goal 12 -bots 4}
ROM=$(realpath "${ROM:-$HERE/build/o2-rig/acro.bin}")
LSTDIR=$(realpath "${LSTDIR:-$(dirname "$ROM")}")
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
CART=$ROM
if [ "${CONFIG:-0}" = 1 ]; then
    printf '\n[Host1]\ntype=SD\nname=SD\n' >> "$FNDIR/fnconfig.ini"
    cp "$ROM" "$FNDIR/SD/acro.bin"
    CART=$(realpath "${CONFIGBIN:-$HOME/Workspace/fujinet-config/o2/build/config.bin}")
fi

export RIG OUT DEVSET BOIP HERE SCEN CART FNDIR FNPC O2SIM_LST="$LSTDIR/acro_p4.lst"
export EXTRA=${EXTRA:-} ALIAS=${ALIAS:-} NOSERVER=${NOSERVER:-} SRV=9917 TAP=9919
[ -z "$ALIAS" ] || SRV=9916 TAP=9917    # (the port such an image dials is the tap's)
export VIA=${VIA:-$SRV}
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
    if [ -z "$NOSERVER" ]; then
        "$RIG/acrod" -stream :$SRV -seed 7 $DEVSET > "$OUT/server.log" 2>&1 &
        pids="$pids $!"
        for try in $(seq 40); do ss -ltn | grep -q ":$SRV " && break; sleep 0.25; done
    fi
    ( cd "$FNDIR" && exec "$FNPC/fujinet" -u http://127.0.0.1:8001 > "$RIG/fujinet.log" 2>&1 ) &
    pids="$pids $!"
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & pids="$pids $!"; fi
    "$RIG/acrotap" -cols 16 -out "$OUT/tap.txt" 127.0.0.1:$TAP 127.0.0.1:$VIA > "$OUT/acrotap.log" 2>&1 & pids="$pids $!"
    for try in $(seq 40); do ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
    O2SIM_FUJINET=127.0.0.1:$BOIP python3 -u "$HERE/tools/o2sim/o2sim.py" "$SCEN" "$OUT" "$CART" > "$OUT/sim.log" 2>&1
'
code=0
grep -v "^RAM\|^CHECK\|^fujinet:\|\.png$" "$OUT/sim.log" || true
python3 "$HERE/tools/o2sim/screen.py" "$OUT/sim.log" "$O2SIM_LST" ${V:+-v} || code=1
echo "rig exit $code"
exit $code
