#!/usr/bin/env bash
# isa.sh -- the client on the FujiNet card's ROM: no FUJINET.SYS and no
# serial port, so no wire of its own answers and every call is
# fujinet-lib's, waited on (src/msdos/fbnet.c: nt_blocking). The machine is
# the FujiNet Go MS-DOS desktop's core (86Box with the card in it, and the
# FujiNet itself in the same process), headless, in a network namespace of
# its own with a private acrod. Never the production server.
#
#   tools/dossim/isa.sh SECONDS OUTDIR
#
# The program is 86box.sh's (build/msdos-bench; BDIR= another): it plays by
# itself and writes A:\STATS.TXT, printed at the end with the screen as it
# was left (OUTDIR/screen.png). MACHINE: xt (default: an IBM XT with a CGA;
# VIDEO=vga) or pcjr (128K).
# DESKTOP: the desktop's build (default ~/Workspace/fujinet-go-msdos-desktop/
# build-kde); FNLIBSO: its FujiNet (default the installed one); DATA: its
# data folder (ROMs, the card's ROM, the FujiNet's data).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SECS=$1
OUT=$(realpath -m "$2")
RIG=$(realpath -m "${RIG:-$HERE/build/rig-isa}")
B=$(realpath "${BDIR:-$HERE/build/msdos-bench}")
MACHINE=${MACHINE:-xt}
DESKTOP=${DESKTOP:-$HOME/Workspace/fujinet-go-msdos-desktop/build-kde}
FNLIBSO=${FNLIBSO:-/usr/local/lib/fujinet-go-msdos/libfujinet.so}
DATA=${DATA:-$HOME/.local/share/fujinet-go-msdos}
BOOT=${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}
DEVSET=${DEVSET--write 22 -vote 12 -talk 6 -goal 40 -bots 4}
mkdir -p "$OUT"
rm -rf "$RIG"; mkdir -p "$RIG/fn/SD/FujiNet" "$RIG/vm"

# the floppy: DOS and the program; no CONFIG.SYS (the ROM is the driver)
cp "$BOOT" "$RIG/boot.img"
printf '@ECHO OFF\r\nACRO\r\n' > "$RIG/autoexec.bat"
mcopy -o -i "$RIG/boot.img" "$RIG/autoexec.bat" ::AUTOEXEC.BAT
mcopy -o -i "$RIG/boot.img" "$B/acro.exe" ::ACRO.EXE
mdel -i "$RIG/boot.img" ::CONFIG.SYS ::STATS.TXT 2>/dev/null || true

# the FujiNet: the desktop's data, no hosts or mounts, the lobby's appkeys
cp -a "$DATA/fujinet/data" "$RIG/fn/"
python3 - "$DATA/fujinet/fnconfig.ini" "$RIG/fn/fnconfig.ini" <<'PY'
import re, sys
out, sec = [], ""
for line in open(sys.argv[1]).read().splitlines():
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
    if sec in ("GoogleDrive", "S3", "OneDrive") or re.match(r"(Host|Mount)\d", sec):
        continue
    out.append(line)
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY
BOIP=$(sed -n '/^\[BOIP\]/,/^\[/s/^port=//p' "$RIG/fn/fnconfig.ini" | head -1)
printf '%s' "${NAME:-DOS}" > "$RIG/fn/SD/FujiNet/00010100.key"
printf '%s' "tcp://127.0.0.1:9917/?table=${TABLE:-dev1}" > "$RIG/fn/SD/FujiNet/00010115.key"
( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod )

case "$MACHINE" in
xt)   video=${VIDEO:-cga}
      SETS=(--set Machine/machine=ibmxt86 --set Machine/cpu_family=8088 --set Machine/cpu_speed=4772728
            --set Machine/cpu_multi=1 --set Machine/mem_size=640 --set "IBM XT (1986)/bios=ibm5160_050986"
            --set Video/gfxcard=$video --set "Input devices/keyboard_type=keyboard_pc_xt") ;;
pcjr) SETS=(--set Machine/machine=ibmpcjr --set Machine/cpu_family=8088 --set Machine/cpu_speed=4772728
            --set Machine/cpu_multi=1 --set Machine/mem_size=128 --set Video/gfxcard=internal) ;;
*)    echo "MACHINE=xt or pcjr" >&2; exit 2 ;;
esac
SETS+=(--set "Input devices/joystick_type=none" --set "Floppy and CD-ROM drives/fdd_02_type=none"
       --set "Other peripherals/isarom0_type=fujinet_isa" --set "FujiNet ISA #1/base=02C0"
       --set "FujiNet ISA #1/bios_addr=CC000" --set "FujiNet ISA #1/fd4=0"
       --set "FujiNet ISA #1/rom_file=$DATA/86box/roms/network/fujinet/fujiisa.rom"
       --set "FujiNet ISA #1/host=127.0.0.1" --set "FujiNet ISA #1/port=$BOIP")

export RIG OUT SECS DEVSET DESKTOP FNLIBSO DATA
printf '%s\0' "${SETS[@]}" > "$RIG/sets"
unshare -rn bash -c '
    ip link set lo up
    "$RIG/acrod" -stream :9917 -seed 7 $DEVSET > "$OUT/server.log" 2>&1 &
    srv=$!
    trap "kill $srv 2>/dev/null; true" EXIT
    for i in $(seq 40); do ss -ltn | grep -q ":9917 " && break; sleep 0.25; done
    mapfile -d "" -t sets < "$RIG/sets"
    env -u WAYLAND_DISPLAY -u DISPLAY QT_QPA_PLATFORM=offscreen SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        "$DESKTOP/core/msdos_headless" --vm "$RIG/vm" --rom-dir "$DATA/roms" "${sets[@]}" \
        --floppy "$RIG/boot.img" --seconds "$SECS" --ppm "$OUT/screen.ppm" --screen-text \
        --fujinet "$FNLIBSO" --fujinet-root "$RIG/fn" > "$OUT/headless.log" 2>&1 || echo "msdos_headless: $?" >> "$OUT/headless.log"
'
[ -f "$OUT/screen.ppm" ] && magick "$OUT/screen.ppm" "$OUT/screen.png" && rm -f "$OUT/screen.ppm"
echo "--- the server"
cat "$OUT/server.log"
echo "--- A:\\STATS.TXT"
mtype -i "$RIG/boot.img" ::STATS.TXT 2>/dev/null || echo "(no STATS.TXT: the program did not get that far; see $OUT/headless.log)"
