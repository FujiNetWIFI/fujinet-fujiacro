#!/usr/bin/env bash
# 86box.sh -- FujiAcro at a real PC's speed: 86Box (cycle-exact: a 4.77 MHz
# 8088 with CGA's wait states, a PCjr, an XT with a VGA ...), headless, live
# against a private acrod and a fujinet-pc in a network namespace of their
# own. MAME's 8088 runs two or three times too fast to time anything. (From
# FujiNet Golf's.)
#
#   tools/dossim/86box.sh SECONDS OUTDIR
#
# The program is a rig's: `make msdos XFLAGS=-DBENCH B=build/msdos-bench
# OUT=build/msdos-bench`. It times the screen, plays by itself, and writes
# A:\STATS.TXT at every result (src/msdos/bench.c), printed at the end.
#
# VM is the 86Box machine copied (default ~/Vintage/IBM 5150 PC: a 4.77 MHz
# 8088 with CGA); VMSET, settings over the VM's in the rig's copy only:
# "Section|key = value" items separated by ';' (an empty value drops the key):
#   the PCjr:        VM="$HOME/Vintage/IBM 4860 PCjr" PORT=1
#   an XT and a VGA: VMSET='Machine|machine = ibmxt; Machine|mem_size = 640;Video|gfxcard = oti037c'
# FUJINET.SYS is on COM2 (PORT) at BAUD (9600; 86Box's port delivers faster
# than a real one). SHOTS=N: on a private Xvnc display (XDISP, default :96;
# never the desktop's), the screen grabbed every N seconds.
set -euo pipefail
HERE=$(cd "$(dirname "$0")/../.." && pwd)
SECS=$1
OUT=$(realpath -m "$2")
LIVE=1
RIG=$(realpath -m "${RIG:-$HERE/build/rig-86box}")
VM=${VM:-$HOME/Vintage/IBM 5150 PC}
BOOT=${BOOT:-$HOME/Vintage/IBM 5160 PCXT/fn-dos21.img}
PROG=ACRO
B=${BDIR:-$HERE/build/msdos-bench}
EXE=$(realpath "$B/acro.exe")
VMSET=${VMSET:-}
SHOTS=${SHOTS:-}
XDISP=${XDISP:-:96}
BAUD=${BAUD:-9600}
BOIP=${BOIP:-1993}
PORT=${PORT:-2}
mkdir -p "$RIG" "$OUT"

# the floppy: DOS, the program run by AUTOEXEC.BAT; no FUJINET.SYS, or
# FUJINET.SYS on the serial port (LIVE)
cp "$BOOT" "$RIG/boot.img"
printf '@ECHO OFF\r\n%s\r\n' "$PROG" > "$RIG/autoexec.bat"
mcopy -o -i "$RIG/boot.img" "$RIG/autoexec.bat" ::AUTOEXEC.BAT
mcopy -o -i "$RIG/boot.img" "$EXE" "::$PROG.EXE"
mdel -i "$RIG/boot.img" ::STATS.TXT 2>/dev/null || true
rm -f "$OUT"/stats.txt "$OUT"/shot*.png
{
    printf 'DEVICE=FUJINET.SYS FUJI_PORT=%s FUJI_BPS=%s\r\n' "$PORT" "$BAUD" > "$RIG/config.sys"
    mcopy -o -i "$RIG/boot.img" "$RIG/config.sys" ::CONFIG.SYS
    FNPC=${FNPC:-$HOME/Workspace/fujinet-pc-rs232/build/dist}
    rm -rf "$RIG/fn"; mkdir -p "$RIG/fn/SD/FujiNet"
    cp "$FNPC/fujinet" "$RIG/fn/"
    cp -a "$FNPC/data" "$RIG/fn/"
    python3 - "$FNPC/fnconfig.ini" "$RIG/fn/fnconfig.ini" "$BOIP" "$BAUD" <<'PY'
import re, sys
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
PY
    # the lobby's appkeys (creator 1, app 1): key 0 the name, key 15h the room
    printf '%s' "${NAME:-DOS}" > "$RIG/fn/SD/FujiNet/00010100.key"
    printf '%s' "tcp://127.0.0.1:9917/?table=${TABLE:-dev1}" > "$RIG/fn/SD/FujiNet/00010115.key"
    ( cd "$HERE/server" && go build -o "$RIG/acrod" ./cmd/acrod )
}

# the machine: the VM's settings, headless, our floppy
rm -rf "$RIG/vm"; mkdir -p "$RIG/vm"
[ -d "$VM/nvr" ] && cp -a "$VM/nvr" "$RIG/vm/"
CFG=$VM/86box.cfg; [ -f "$CFG" ] || CFG=$VM/86Box.cfg
python3 - "$CFG" "$RIG/vm/86box.cfg" "$RIG/boot.img" "$VMSET" "$BOIP" "$LIVE" <<'PY'
import re, sys
sets = {}
for item in sys.argv[4].split(";"):
    if "|" in item:
        sec_, kv = item.split("|", 1)
        k, _, v = kv.partition("=")
        sets.setdefault(sec_.strip(), {})[k.strip()] = v.strip()
out, sec = [], ""
lines = open(sys.argv[1]).read().splitlines()
seen = set()
for i, line in enumerate(lines):
    m = re.match(r"\[(.*)\]", line)
    if m:
        sec = m.group(1)
        seen.add(sec)
    # no disks but ours; no window's renderer, place or sound
    if line.startswith(("fdd_01_fn", "fdd_02_fn", "fdd_0", "vid_renderer", "hdd_", "hdc")) \
            and "history" not in line and "type" not in line:
        continue
    if sec.startswith("FujiNet (BoIP)") and line.startswith("port"):
        line = "port = " + sys.argv[5]
    k = line.split("=")[0].strip()
    if not m and k in sets.get(sec, {}):
        v = sets[sec].pop(k)
        if not v:
            continue
        line = k + " = " + v
    out.append(line)
    if sec == "General" and m:
        out.append("vid_renderer = qt_software")
    if sec == "Floppy and CD-ROM drives" and m:
        out.append("fdd_01_fn = " + sys.argv[3])
    nxt = lines[i + 1] if i + 1 < len(lines) else "["
    if nxt.startswith("[") and sec in sets:              # the section's end: what it lacked
        out += [k2 + " = " + v2 for k2, v2 in sets.pop(sec).items() if v2]
if "Floppy and CD-ROM drives" not in seen:
    out += ["", "[Floppy and CD-ROM drives]", "fdd_01_fn = " + sys.argv[3]]
for sec_, kv in sets.items():                            # sections it lacked
    out += ["", "[" + sec_ + "]"] + [k2 + " = " + v2 for k2, v2 in kv.items() if v2]
open(sys.argv[2], "w").write("\n".join(out) + "\n")
PY

# 86Box for SECS seconds at most
box() {
    local xv= sh= pid n=0
    if [ -n "$SHOTS" ]; then
        if [ -e "/tmp/.X${XDISP#:}-lock" ]; then echo "display $XDISP is in use: XDISP=" >&2; return 1; fi
        mkdir -p /tmp/acro86
        Xvnc "$XDISP" -SecurityTypes None -geometry 1600x1300 -depth 24 -rfbunixpath /tmp/acro86/v.sock \
            -nolisten tcp > "$RIG/xvnc.log" 2>&1 &
        xv=$!
        sleep 1
        ( k=0; while sleep "$SHOTS"; do k=$((k + 1));
            import -display "$XDISP" -window root "$OUT/shot$(printf %03d $k).png" 2>/dev/null; done ) &
        sh=$!
        ( unset WAYLAND_DISPLAY
          DISPLAY=$XDISP QT_QPA_PLATFORM=xcb exec 86Box -N -P "$RIG/vm" > "$RIG/86box.log" 2>&1 ) &
    else
        ( unset WAYLAND_DISPLAY DISPLAY
          QT_QPA_PLATFORM=offscreen exec 86Box -N -P "$RIG/vm" > "$RIG/86box.log" 2>&1 ) &
    fi
    pid=$!
    while kill -0 $pid 2>/dev/null && [ $n -lt "$SECS" ]; do
        sleep 5; n=$((n + 5))
    done
    kill -KILL $pid 2>/dev/null || true
    wait $pid 2>/dev/null || true
    [ -n "$sh" ] && kill $sh 2>/dev/null || true
    [ -n "$xv" ] && kill $xv 2>/dev/null || true
    return 0
}

export RIG OUT SECS BOIP SHOTS XDISP LIVE
export -f box
DEVSET=${DEVSET--write 22 -vote 12 -talk 6 -goal 40 -bots 4} unshare -rn bash -c '
        ip link set lo up
        "$RIG/acrod" -stream :9917 -seed 7 $DEVSET > "$OUT/server.log" 2>&1 &
        srv=$!
        ( cd "$RIG/fn" && exec ./fujinet > "$OUT/fujinet.log" 2>&1 ) &
        fn=$!
        trap "kill $srv $fn 2>/dev/null; true" EXIT
        for i in $(seq 40); do ss -ltn | grep -q ":9917 " && ss -ltn | grep -q ":$BOIP " && break; sleep 0.25; done
        box
'
    mtype -i "$RIG/boot.img" ::STATS.TXT > "$OUT/stats.txt" 2>/dev/null || echo "(no STATS.TXT)" > "$OUT/stats.txt"
cat "$OUT/stats.txt"

