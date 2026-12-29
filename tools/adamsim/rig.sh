#!/usr/bin/env bash
# rig.sh -- the Adam client live: a private acrod, FujiNet-PC (the ADAM
# build) and adamcore (tools/adamsim/adamrun), all in a network
# namespace of their own (unshare -rn), so nothing reaches the real server.
#
#   tools/adamsim/rig.sh SCENARIO OUTDIR
#
# Uses r2r/adam/acro.ddp and build/adam/acro.map as built (IMAGE=, MAP= for
# others; a .dsk is mounted as a disk). Starts acrod on 9917 with DEVSET (the dev
# rooms' settings, its flags), FujiNet-PC with the image as the Adam's first medium and the
# lobby's appkeys seeded: name NAME (default ADM), server
# tcp://127.0.0.1:9917/?table=TABLE (default dev1; ROOM= overrides, ROOM=
# empty: none, so the title and the room list). EOS boots the image from the
# FujiNet, as on the machine. Then SCENARIO is run in real time (adamrun's
# language: wait, until, poke, peek, key, joy, shot ...); the pictures come
# out as PNGs. CONFIG=1: boot through the FujiNet's CONFIG (the scenario
# presses its BOOT key: key 0x86). EXTRA: a command run in the namespace
# first (a proxy in front of the server). ALIAS=name: the private acrod
# answers to that host name too (an image built with SERVER=name:9917).
# FAULT=hold: each network read fails once and the FujiNet keeps the reply,
# as on a real Adam when the bus drops the master's CLR (adamcore never does
# that by itself). FAULT=lose40: every 40th reply is lost for good. Either
# needs FNPC_DIST from a FujiNet-PC built with tools/adamsim/clrfault.patch.
# The copied fujinet-pc config loses its cloud sections (they hold tokens).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-adam}")
NAME=${NAME-ADM}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9917/?table=$TABLE}
DEVSET=${DEVSET--write 25 -vote 20 -talk 8 -goal 12 -bots 4}
IMAGE=${IMAGE:-$HERE/r2r/adam/acro.ddp}
EXT=${IMAGE##*.}
MAP=${MAP:-$HERE/build/adam/acro.map}
FNPC_DIST=${FNPC_DIST:-$HOME/Workspace/fujinet-pc-adam/build/dist}
if [ -n "${FAULT:-}" ]; then
    grep -aq FN_ADAM_NAK_CLR "$FNPC_DIST/fujinet" ||
        { echo "rig.sh: FAULT needs a FujiNet-PC with clrfault.patch (FNPC_DIST)"; exit 1; }
    export FN_ADAM_NAK_CLR=$FAULT
fi
mkdir -p "$RIG" "$OUT"
find "$OUT" -maxdepth 1 \( -name "*.txt" -o -name "*.png" -o -name "*.mem" -o -name "*.csv" \) -delete
( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod )
make -s -C "$HERE/tools/adamsim" > /dev/null

rm -rf "$RIG/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/data" "$RIG/fn/"
python3 - "$FNPC_DIST/fnconfig.ini" "$RIG/fn/fnconfig.ini" "${CONFIG:-0}" "$EXT" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1], newline="").read().replace("\r", "").splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive", "BOIP") or re.match(r"Mount\d+$", sec):
        continue
    if line.startswith("configenabled="):
        line = "configenabled=" + sys.argv[3]
    if line.startswith("boot_mode="):
        line = "boot_mode=0"
    out.append(line)
out += ["[Mount1]", "hostslot=1", "path=/acro." + sys.argv[4], "mode=r", "", "[BOIP]", "enabled=1", "host=127.0.0.1", "port=9990"]
open(sys.argv[2], "w", newline="").write("\r\n".join(out) + "\r\n")
PY
cp "$IMAGE" "$RIG/fn/SD/acro.$EXT"
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010115.key"

export RIG OUT HERE SCEN MAP DEVSET EXTRA ALIAS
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
    # the emulator listens on the AdamNet link; FujiNet-PC dials it
    ADAMRUN_BOIP=9990 "$HERE/tools/adamsim/adamrun" "$MAP" "$SCEN" "$OUT" > "$OUT/adamrun.log" 2>&1 &
    emu=$!
    for i in $(seq 40); do ss -ltn | grep -q ":9990 " && break; sleep 0.25; done
    ( cd "$RIG/fn" && exec ./fujinet -c fnconfig.ini -s SD -u http://127.0.0.1:8031 ) > "$OUT/fn.log" 2>&1 &
    pids="$pids $!"
    wait $emu
    echo "adamrun exit $?"
    cat "$OUT/adamrun.log" | tail -40
'
python3 - "$OUT" <<'PY'
import glob, os, sys
from PIL import Image
for f in glob.glob(os.path.join(sys.argv[1], "*.ppm")):
    im = Image.open(f)
    im = im.resize((int(im.size[0] * 2 * 73 / 64), im.size[1] * 2), Image.NEAREST)
    im.save(f[:-4] + ".png")
    os.remove(f)
PY
python3 "$HERE/tools/adamsim/text.py" "$OUT"
