#!/usr/bin/env bash
# rig.sh -- the Atari client live: a private server, bots, FujiNet and asim
# over NetSIO, all in a network namespace of their own (unshare -rn).
# (From FujiNet Golf's.)
#
#   tools/atarisim/rig.sh ASIM_SCRIPT OUTDIR
#
# Uses r2r/atari/acro.atr as built (BUILD=1: `make atari`
# first) and builds the server into RIG. Starts acrod on 9917 (its bots
# fill the room when the host starts: the Atari is the host), a copy of
# fujinet-pc-atari (NetSIO 9997) with the disk in slot 1 from its SD and
# the lobby's appkeys seeded: name NAME (ATR), server
# tcp://127.0.0.1:9917/?table=TABLE (default dev1; ROOM= overrides, ROOM=
# empty: none). DEVSET: the dev rooms' settings (acrod's flags; default
# "-write 25 -vote 20 -talk 8 -goal 12 -bots 4"). Then runs asim on
# ASIM_SCRIPT in real time.
#
# The script is asim's own language (asim.c): it starts with "wait 120"
# and "coldstart" (FujiNet is there by then); @symbol[+n] stands for that
# address in build/atari/acro.map, in hex. XL=1: an 800XL; PAL=1: a
# PAL machine; OS=file: Atari's own OS ROM in place of AltirraOS (the timing
# of the display's interrupts is the ROM's: tools/atarisim/dlicheck.py -log
# reads a script's `dli` log). GO=1: FujiNet Go Atari 800's own core in
# asim's place (tools/atarisim/gorun: `make -C tools/atarisim gorun`), the
# same script; its `film NAME N` holds N frames of a screen to each other.
# ATR=file MAP=file: another disk than r2r/atari/acro.atr and its map (an
# older build's). EXTRA: a command run in the namespace (in the background)
# before asim, e.g. a proxy in front of the server. The ports
# are the namespace's alone. The copied fujinet-pc config loses its cloud
# sections (they hold tokens). Kills what it started when asim ends.
# ALIAS=name: the private acrod answers to that host name too, in the
# namespace alone (its own /etc/hosts): for an image built with
# SERVER=name:9917, before it goes anywhere.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCRIPT=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-atari}")
NAME=${NAME-ATR}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9917/?table=$TABLE}
FNPC_DIST=${FNPC_DIST:-$HOME/Workspace/fujinet-pc-atari/build/dist}
ASIM=$HERE/tools/atarisim/asim
MAP=${MAP:-$HERE/build/atari/acro.map}
mkdir -p "$RIG" "$OUT"
find "$OUT" -maxdepth 1 \( -name "*.scr" -o -name "*.mem" -o -name "*.regs" -o -name "*.png" \) -delete

if [ "${BUILD:-0}" = 1 ]; then
    ( cd "$HERE" && make atari > "$RIG/build.log" 2>&1 ) || { tail -20 "$RIG/build.log"; exit 1; }
fi
( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod )

# the script, its symbols resolved
python3 - "$MAP" "$SCRIPT" "$OUT/script.txt" <<'PY'
import re, sys
t = open(sys.argv[1]).read().split("Exports list by name:")[1].split("Exports list by value:")[0]
s = {n: int(a, 16) for n, a in re.findall(r"(\S+)\s+([0-9A-F]{6})\s+\S+", t)}
def addr(m):
    n = m.group(1)
    return "%x" % ((s["_" + n] if "_" + n in s else s[n]) + int(m.group(2) or "0", 0))
src = open(sys.argv[2]).read()
open(sys.argv[3], "w").write(re.sub(r"@(\w+)(?:\+(\w+))?", lambda m: addr(m), src))
PY

# fujinet-pc
rm -rf "$RIG/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
cp -a "$FNPC_DIST/fujinet" "$FNPC_DIST/run-fujinet" "$FNPC_DIST/data" "$RIG/fn/"
python3 - "$FNPC_DIST/fnconfig.ini" "$RIG/fn/fnconfig.ini" <<'PY'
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
    if sec == "Mount1" and line.startswith("hostslot="):
        line = "hostslot=1"                     # (1-based)
    if sec == "Mount1" and line.startswith("path="):
        line = "path=/acro.atr"
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
cp "${ATR:-$HERE/r2r/atari/acro.atr}" "$RIG/fn/SD/acro.atr"
[ -n "$NAME" ] && printf '%s' "$NAME" > "$RIG/fn/SD/FujiNet/00010100.key"
[ -n "$ROOM" ] && printf '%s' "$ROOM" > "$RIG/fn/SD/FujiNet/00010115.key"

DEVSET=${DEVSET--write 25 -vote 20 -talk 8 -goal 12 -bots 4}
export SEED RIG OUT ASIM XL PAL OS TABLE EXTRA DEVSET ALIAS GO MAP SECS
exec unshare -rn ${ALIAS:+-m} bash -c '
    ip link set lo up
    if [ -n "${ALIAS:-}" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    "$RIG/acrod" -stream :9917 -seed ${SEED:-7} $DEVSET > "$RIG/server.log" 2>&1 &
    srv=$!
    ( cd "$RIG/fn" && exec setsid ./run-fujinet -u http://127.0.0.1:8013 -c fnconfig.ini -s SD ) \
        > "$RIG/fn.log" 2>&1 &
    fn=$!
    bots=
    trap "kill -- -$fn $srv \$bots 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9917 " && break; sleep 0.25; done
    if [ -n "${EXTRA:-}" ]; then bash -c "$EXTRA" > "$RIG/extra.log" 2>&1 & bots="$bots $!"; fi
    sleep 1
    if [ -n "${GO:-}" ]; then
        timeout "${SECS:-900}" "$(dirname "$ASIM")/gorun" 127.0.0.1:9997 "$MAP" "$OUT/script.txt" "$OUT" > "$OUT/asim.log" 2>&1 || true
    else
        "$ASIM" ${XL:+-xl} ${PAL:+-pal} ${OS:+-os "$OS"} -netsio 9997 - "$OUT/script.txt" "$OUT" > "$OUT/asim.log" 2>&1 || true
    fi
    grep -v "^$" "$OUT/asim.log" | tail -40
'
