#!/usr/bin/env bash
# rig.sh -- a CoCo client live: a private acrod, fujinet-pc (the CoCo build,
# DriveWire over the Becker port 65504) and MAME's CoCo, all in a network
# namespace of their own (unshare -rn). FujiNet Golf's tools/cocosim/rig.sh;
# the CoCo's counterpart of tools/atarisim/rig.sh.
#
#   tools/cocosim/rig.sh SCRIPT OUTDIR
#
# Uses r2r/coco/acro.dsk as built (BUILD=1: `make coco` first; DISK= another,
# with MAPDIR its maps' folder, e.g. the TEST build's). Starts acrod on 9917
# with DEVSET (the dev rooms' settings, acrod's flags) and
# fujinet-pc with the disk mounted and the lobby's appkeys seeded: name NAME
# (default CC; CC3 on a CoCo 3), server tcp://127.0.0.1:9917/?table=TABLE
# (default dev1; ROOM= overrides, ROOM= empty: none, so the title and the
# rooms). MACHINE=coco3 runs the CoCo 3 (HDB-DOS hdbk3; the CoCo 1/2's is
# hdbk12), coco3p a 50 Hz one. EXTRA: a command run in the namespace first
# (tools/atarisim/badlink.py in front of the server). ALIAS=name: the private acrod answers to
# that host name too, in the namespace alone: for a disk built with
# SERVER=name:9917, before it goes anywhere. SCRIPT is cocosim.py's
# language; the game is booted by HDB-DOS from the FujiNet's disk
# (AUTOEXEC.BAS). The copied FujiNet config loses its cloud sections (they
# hold tokens). NOAUTO=1 takes AUTOEXEC.BAS off the rig's copy of the disk,
# so HDB-DOS stops at OK; COCO_BOOT (cocosim.py) types the command, e.g.
# RUNM"ACRO" as the lobby does. Never the production server or the
# lobby.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCRIPT=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-coco}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-coco/build/dist}
MACHINE=${MACHINE:-coco2b}
DISK=${DISK:-$HERE/r2r/coco/acro.dsk}
MAPDIR=${MAPDIR:-$HERE/build/coco}
if [ "${MACHINE#coco3}" != "$MACHINE" ]; then    # coco3, coco3p (PAL)
    NAME=${NAME-CC3}; MAP=$MAPDIR/acro3.map; BIOS=${COCO_BIOS:-hdbk3}
else
    NAME=${NAME-CC}; MAP=$MAPDIR/acro2.map; BIOS=${COCO_BIOS:-hdbk12}
fi
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9917/?table=$TABLE}
DEVSET=${DEVSET--write 25 -vote 20 -talk 8 -goal 12 -bots 4}
WEB=${WEB:-8123}
mkdir -p "$RIG" "$OUT"
find "$OUT" -maxdepth 1 \( -name "*.txt" -o -name "*.png" -o -name "*.mem" -o -name "*.csv" \) -delete
if [ "${BUILD:-0}" = 1 ]; then
    make -C "$HERE" coco > "$RIG/build.log" 2>&1 || { tail -20 "$RIG/build.log"; exit 1; }
fi
( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod )

# FujiNet's root: a copy of the CoCo build's, with our disk
rm -rf "${RIG:?}/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp -a "$FNPC/fujinet" "$FNPC/data" "$RIG/fn/"
python3 - "$FNPC/fnconfig.ini" "$RIG/fn/fnconfig.ini" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive"):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
cp "$DISK" "$RIG/fn/SD/acro.dsk"
if [ "${NOAUTO:-0}" = 1 ]; then    # as the lobby leaves it: no AUTOEXEC.BAS run (COCO_BOOT='RUNM"ACRO"')
    "${DECB:-$HOME/Workspace/toolshed/build/unix/decb/decb}" kill "$RIG/fn/SD/acro.dsk,AUTOEXEC.BAS"
fi
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010115.key"

export SEED RIG OUT HERE DEVSET EXTRA MACHINE WEB MAP SCRIPT BIOS ALIAS
exec unshare -rn ${ALIAS:+-m} bash -c '
    ip link set lo up
    if [ -n "${ALIAS:-}" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    "$RIG/acrod" -stream :9917 -seed ${SEED:-7} $DEVSET > "$RIG/server.log" 2>&1 &
    pids="$!"
    trap "kill $pids 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9917 " && break; sleep 0.25; done
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$RIG/extra.log" 2>&1 & pids="$pids $!"; fi
    cd "$RIG/fn"
    ./fujinet -c fnconfig.ini -s SD -u "http://127.0.0.1:$WEB" > "$RIG/fujinet.log" 2>&1 &
    pids="$pids $!"
    for i in $(seq 40); do ss -ltn | grep -q ":65504 " && break; sleep 0.25; done
    sleep 1
    curl -s -X POST "http://127.0.0.1:$WEB/api/v1/drives/1/mount" -H "Content-Type: application/json" \
        -d "{\"path\":\"/acro.dsk\",\"host_slot\":0,\"mode\":\"r\"}" > "$RIG/mount.log" 2>&1 || true
    cd "$HERE"
    MACHINE=$MACHINE COCO_BECKER=1 COCO_BIOS=$BIOS COCOSIM_SECONDS=${COCOSIM_SECONDS:-300} \
        python3 tools/cocosim/cocosim.py - "$MAP" "$SCRIPT" "$OUT" > "$OUT/cocosim.log" 2>&1
    echo "cocosim exit $?" >> "$OUT/cocosim.log"
    python3 tools/cocosim/text.py "$OUT"
    tail -20 "$OUT/cocosim.log"
'
