#!/usr/bin/env bash
# rig.sh -- the MS-DOS client live: a private acrod, a fujinet-pc (the RS232
# build) on BoIP, and MAME's IBM PC (or PCjr) with FUJINET.SYS on its serial
# port, its null modem a socket to that FujiNet (dossim.py), all in a
# network namespace of their own (unshare -rn). (From FujiNet Golf's.)
#
#   tools/dossim/rig.sh SCENARIO OUTDIR
#
# VER=cga (default: MAME's ibm5150 with a CGA), vga (-isa1 vga), ega, mda,
# or jr: the PCjr with 128K (MAME 0.289's does not boot: ~/Workspace/mame/
# mamed, 0.263, through a folder of links in RIG; FUJINET.SYS on its one
# serial port, PORT=2, at 9600).
#
# Uses build/msdos/acro.exe as built (BDIR= another folder) and builds the
# server into RIG. acrod on 9917 with DEVSET (the dev rooms' settings, its
# flags), and a copy of fujinet-pc-rs232's dist (FNPC; never the live one)
# with the lobby's appkeys seeded: name NAME (DOS), server
# tcp://127.0.0.1:9917/?table=TABLE (default dev1; ROOM= overrides, ROOM=
# empty: none, so the title, the name and the rooms). BAUD (default 115200;
# jr 9600) is FUJINET.SYS's and the null modem's, PORT its FUJI_PORT.
# EXTRA: a command run in the namespace first (tools/atarisim/badlink.py in
# front of the server). MAMEX: more MAME arguments. ALIAS=name: the private
# acrod answers to that name too. AUTOEXEC: another line than ACRO (MODE BW80,
# then ACRO: "MODE BW80\\nACRO"). DOSWAV=file: the sound.
# Never the production server or the lobby.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=$(realpath "$1")
OUT=$(realpath -m "$2")
VER=${VER:-cga}
RIG=$(realpath -m "${RIG:-$HERE/build/rig-msdos-$VER}")
FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
BOOT=${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}
NAME=${NAME-DOS}
TABLE=${TABLE:-dev1}
ROOM=${ROOM-tcp://127.0.0.1:9917/?table=$TABLE}
DEVSET=${DEVSET--write 25 -vote 20 -talk 8 -goal 12 -bots 4}
BOIP=${BOIP:-1989}
B=$(realpath "${BDIR:-$HERE/build/msdos}")
mkdir -p "$RIG" "$OUT"
find "$OUT" -maxdepth 1 \( -name "*.txt" -o -name "*.png" -o -name "*.mem" -o -name "*.csv" \) -delete
MACHINE=ibm5150
MAMEDIR=${MAME:-$HOME/Workspace/mame}
RAMOPT=
case "$VER" in
cga) MAMEARGS="" ;;
vga) MAMEARGS="-isa1 vga" ;;
ega) MAMEARGS="-isa1 ega" ;;
mda) MAMEARGS="-isa1 mda"; export DOSSIM_SEG=B000 ;;
jr)  MAMEARGS=""; MACHINE=ibmpcjr
     BAUD=${BAUD:-9600}; PORT=${PORT:-2}
     if [ -z "${MAME:-}" ]; then        # the older MAME, as ./mame beside its roms
         mkdir -p "$RIG/mamed"
         ln -sfn "$HOME/Workspace/mame/mamed" "$RIG/mamed/mame"
         ln -sfn "$HOME/Workspace/mame/roms" "$RIG/mamed/roms"
         MAMEDIR=$RIG/mamed
         RAMOPT=-ramsize
     fi ;;
*)   echo "VER=cga, vga, ega, mda or jr" >&2; exit 2 ;;
esac
BAUD=${BAUD:-115200}
PORT=${PORT:-1}
MAMEARGS="$MAMEARGS ${MAMEX:-}"
AUTOEXEC=${AUTOEXEC:-ACRO}
( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod )

# FujiNet: the binary and its data, a fresh SD with the appkeys, the config
# without the cloud sections, BoIP on our port
mkdir -p "$RIG/fn/SD/FujiNet"
rm -f "$RIG/fn/fujinet"         # (the last run's may still be ending: its file can't be written over)
cp "$FNPC/fujinet" "$RIG/fn/"
cp -a "$FNPC/data" "$RIG/fn/"
python3 - "$FNPC/fnconfig.ini" "$RIG/fn/fnconfig.ini" "$BOIP" "$BAUD" "$RIG/fn/SD/FujiNet" "$NAME" "$ROOM" <<'PY'
import os, re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive") or re.match(r"(Host|Mount)\d", sec):
        continue
    if sec == "General" and line.startswith("configenabled="):
        line = "configenabled=0"
    if sec == "BOIP" and line.startswith("host="):
        line = "host=127.0.0.1"
    if sec == "BOIP" and line.startswith("port="):
        line = "port=" + sys.argv[3]
    if sec == "Serial" and line.startswith("baud="):
        line = "baud=" + sys.argv[4]
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
# the lobby's appkeys (creator 1, app 1): key 0 the name, key 15h the room
keys = {"00010100.key": sys.argv[6], "00010115.key": sys.argv[7]}
for name, value in keys.items():
    path = os.path.join(sys.argv[5], name)
    if value:
        open(path, "w").write(value)
    elif os.path.exists(path):
        os.unlink(path)
PY

# the boot disk: FUJINET.SYS on the serial port at BAUD
cp "$BOOT" "$RIG/boot.img"
printf 'DEVICE=FUJINET.SYS FUJI_PORT=%s FUJI_BPS=%s\r\n' "$PORT" "$BAUD" > "$RIG/config.sys"
mcopy -o -i "$RIG/boot.img" "$RIG/config.sys" ::CONFIG.SYS

export RIG OUT DEVSET BAUD BOIP HERE SEED SCEN B MAMEARGS MACHINE MAMEDIR RAMOPT AUTOEXEC
export EXTRA=${EXTRA:-} DEBUG=${DEBUG:-} SECONDS_MAX=${SECONDS_MAX:-600} ALIAS=${ALIAS:-}
exec unshare -rn ${ALIAS:+-m} bash -c '
    ip link set lo up
    if [ -n "$ALIAS" ]; then
        printf "127.0.0.1 localhost %s\n" "$ALIAS" > "$RIG/hosts"
        printf "hosts: files\n" > "$RIG/nsswitch.conf"
        mount --bind "$RIG/hosts" /etc/hosts
        mount --bind "$RIG/nsswitch.conf" /etc/nsswitch.conf
    fi
    "$RIG/acrod" -stream :9917 -seed ${SEED:-7} $DEVSET > "$OUT/server.log" 2>&1 &
    srv=$!
    ( cd "$RIG/fn" && exec ./fujinet > "$OUT/fujinet.log" 2>&1 ) &
    fn=$!
    others=
    trap "kill $srv $fn \$others 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9917 " && ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
    if [ -n "$EXTRA" ]; then bash -c "$EXTRA" > "$OUT/extra.log" 2>&1 & others="$!"; fi
    if [ -n "$RAMOPT" ]; then export DOSSIM_RAMOPT=$RAMOPT DOSSIM_RAM=128K; fi
    MAME="$MAMEDIR" DOSSIM_MACHINE=$MACHINE DOSSIM_BOOT="$RIG/boot.img" DOSSIM_FUJINET=127.0.0.1:$BOIP \
    DOSSIM_BAUD=$BAUD DOSSIM_AUTOEXEC="$AUTOEXEC" DOSSIM_MAMEARGS="$MAMEARGS" \
    DOSSIM_SECONDS=$SECONDS_MAX \
        python3 "$HERE/tools/dossim/dossim.py" "$B/acro.exe" "$B/acro.map" "$SCEN" "$OUT"
    echo "dossim exit $?"
    python3 "$HERE/tools/dossim/text.py" "$OUT"
'
