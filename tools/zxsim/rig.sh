#!/usr/bin/env bash
# rig.sh -- the ZX Spectrum client live: a private acrod and the FujiNet Go
# Spectrum desktop's core (tools/zxsim/zxrun: FUSE, the card's firmware, its
# in-process FujiNet), in a network namespace of their own (unshare -rn), so
# nothing reaches the real server.
#
#   tools/zxsim/rig.sh SCRIPT OUTDIR
#
# MODEL (48k plus 128k plus2 plus2a plus3; default 48k); TAP (default
# r2r/zxspectrum/acro.tap) and MAP; DEVSET, acrod's flags for the dev rooms;
# NAME and ROOM, the lobby's appkeys (default ZXS and dev1; empty: none); EXTRA,
# a command run in the namespace after the server; ALIAS, a host name that is
# this machine in there (a tape built with SERVER=name:9917); FNLIB, the
# FujiNet (default the desktop's libfujinet.so).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-zx}")
export NAME=${NAME-ZXS} ROOM=${ROOM-tcp://127.0.0.1:9917/?table=dev1}
DEVSET=${DEVSET--write 25 -vote 20 -talk 8 -goal 12 -bots 4}
TAP=${TAP:-$HERE/r2r/zxspectrum/acro.tap}
MAP=${MAP:-$HERE/build/zxspectrum/acro.map}
FNLIB=${FNLIB:-$HOME/Workspace/fujinet-go-spectrum-desktop/tools/fujinet/work/out/libfujinet.so}
mkdir -p "$RIG" "$OUT"
find "$OUT" -maxdepth 1 \( -name "*.txt" -o -name "*.png" -o -name "*.mem" -o -name "*.csv" \) -delete
( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod )
[ "$HERE/tools/zxsim/zxrun" -nt "$HERE/tools/zxsim/zxrun.c" ] || "$HERE/tools/zxsim/build.sh"
cp "$TAP" "$RIG/acro.tap"; cp "$MAP" "$RIG/acro.map"
export RIG OUT HERE SCEN DEVSET EXTRA ALIAS FNLIB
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
        "$HERE/tools/zxsim/zxrun" "$RIG/run" "$RIG/acro.map" "$RIG/acro.tap" "$FNLIB" "$SCEN" > "$OUT/stdout.log" 2>&1 &
    emu=$!
    pids="$pids $emu"
    code=0; wait $emu || code=$?
    echo "zxrun exit $code"
'
find "$RIG/run" -maxdepth 1 -type f -exec mv -t "$OUT" {} +
tail -n 12 "$OUT/zxrun.log"
python3 "$HERE/tools/zxsim/text.py" "$OUT"
