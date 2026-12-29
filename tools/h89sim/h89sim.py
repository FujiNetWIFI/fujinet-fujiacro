#!/usr/bin/env python3
"""h89sim.py DISK MAP SCRIPT OUTDIR -- a script played on the H89 build in
fujinet-go-h89-desktop's headless H89 with its in-process FujiNet
(h89_session_run, driven step by step; rig.sh runs this). FujiNet Golf's,
with the words of tools/zxsim.

Boots Heath CP/M 2.2.04 from H17 drive 1 with DISK in drive 2 and runs
B:ACRO. H89_OS=hdos: HDOS 2.0, and ACRO.ABS from SY1:; FN0=1 from the
FujiNet's FN0: with FN: loaded (BOOT, a boot disk with FN.DVD:
fujinet-h89's tests/make-hdos-boot.sh). RUN: the command that starts it.
SET: the machine's switches (switches.sw401=8d: 19200 baud). NAME, ROOM:
the lobby's appkeys.

The script, a command a line (# comments); frames are the game's jiffies:

  wait N                 N frames
  until SYM V [N]        till the byte at SYM is V, N frames at most (exit 2)
  say TEXT               typed on the H19's keyboard, a key every KEYGAP frames (5)
  roll TEXT              the same as fast as the terminal sends it
  ret esc bs up down     those keys; key NAME, another (f1, erase, left...)
  answer                 a phrase for the letters in st, and RETURN
  text NAME              the cells the game means to show, once all are sent, to
                         NAME.mem and the H19's picture to NAME.ppm (text.py)
  shot NAME              the picture alone, as it is
  ms N                   N milliseconds (when the game is gone, its frames are too)
  screen NAME            the H19's letters alone, when the game is gone
  rate N                 N frames: passes, the longest, bytes to the terminal
  busy NAME              frames and bytes till the screen is all sent
  echo TEXT              typed a key at a time: the frames till each is on its way to the screen
  peek SYM [N] / poke SYM V
  guard                  the most jiffies a pass took, and the stack left (HDOS)
"""
import os
import re
import shutil
import subprocess
import sys
import time

RIG = os.environ.get("H89_RIG", os.path.expanduser("~/Workspace/fujinet-go-h89-desktop-main"))
HDOS = os.environ.get("H89_OS") == "hdos"
FN0 = HDOS and os.environ.get("FN0") == "1"
BOOT = os.environ.get("BOOT") or os.path.join(RIG, "tools/disks/boot",
                                              "hdos-2.0.h17disk" if HDOS else "cpm-2.2.04-64k.h8d")
WORDS = dict(zip("ABCDEFGHIJKLMNOPQRSTUVWXYZ", (
    "apes build cars down every filthy green hill in just kind little men never only paint quiet red "
    "steel tubs under vast white xylophones yelling zebras").split()))


def symbols(path):
    syms = {}
    for line in open(path):
        found = re.match(r"(\S+)\s+= \$([0-9A-F]+) ;", line)
        if found:
            syms.setdefault(found.group(1), int(found.group(2), 16))
    return syms


class H89:
    def __init__(self, home, disk):
        cmd = [os.environ.get("RUNNER") or os.path.join(RIG, "build/core/h89_session_run"),
               "--roms", os.path.join(RIG, "tools/roms"), "--home", home, "--timeout", "60"]
        for pair in os.environ.get("SET", "").split():
            cmd += ["--set", pair]
        cmd += ["--disk", "h17:1=" + os.path.join(home, "boot.h8d"), "--disk", "h17:2=" + disk, "--stdin"]
        self.proc = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                     stderr=subprocess.STDOUT, text=True, bufsize=1, errors="replace")
        self.log = open(os.path.join(home, "rig.log"), "w")

    def step(self, what):
        """One step; its lines (FujiNet's log shares them, and may end one with the step's mark)."""
        self.proc.stdin.write(what + "\n")
        self.proc.stdin.flush()
        out = []
        while True:
            line = self.proc.stdout.readline()
            if not line:
                raise SystemExit("h89sim: the machine went away during: " + what)
            self.log.write(line)
            line = line.rstrip("\n")
            if line.startswith("[fujinet] "):
                line = line[10:]
            if line.endswith("@@fail"):
                print("h89sim: step failed: " + what)
                return out
            if line.endswith("@@ok"):
                return out
            out.append(line)

    def mem(self, addr, count):
        data = []
        while count > 0:
            part = min(count, 256)
            got = []
            for line in self.step("debug mem 0x%X %d" % (addr, part)):
                found = re.match(r"^[0-9A-F]{4}\s+((?:[0-9A-F]{2} )+)", line + " ")
                if found:
                    got += [int(octet, 16) for octet in found.group(1).split()]
            data += got[:part]
            addr += part
            count -= part
        return data


def boot(machine, home, disk):
    steps = ["until H:", "type B\\r"]
    if not HDOS:
        steps += ["until A>", "wait 500", "prompt A>", "type %s\\r" % (os.environ.get("RUN") or "B:ACRO")]
    else:
        steps += ["wait 3000", "type \\x20", "wait 500", "type \\x20", "prompt ACTION? <BOOT>", "type \\r",
                  "prompt DATE (DD-MMM-YY)?", "type 13-NOV-80\\r", "prompt >"]
        if FN0:
            steps += ["MOUNT", "type LOAD FN:\\r", "wait 3000", "prompt >", "type MOUNT FN0:\\r",
                      "until MOUNTED ON FN0:", "prompt >", "type RUN FN0:ACRO.ABS\\r"]
        else:
            steps += ["type MOUNT SY1:\\r", "wait 2000", "prompt >", "type RUN SY1:ACRO.ABS\\r"]
    for step in steps:
        if step == "MOUNT":
            import urllib.request
            shutil.copy(disk, os.path.join(home, "data/fujinet/SD/ACRO.H8D"))
            urllib.request.urlopen("http://127.0.0.1:11513/mount?hostslot=0&deviceslot=0&mode=1"
                                   "&filename=/ACRO.H8D").read()
        else:
            machine.step(step)


def main():
    disk, mapfile, script, out = [os.path.abspath(arg) for arg in sys.argv[1:5]]
    home = os.path.join(out, "home")
    shutil.rmtree(home, ignore_errors=True)
    keys = os.path.join(home, "data/fujinet/SD/FujiNet")
    os.makedirs(keys)
    shutil.copy(BOOT, os.path.join(home, "boot.h8d"))
    os.chmod(os.path.join(home, "boot.h8d"), 0o644)
    shutil.copy(disk, os.path.join(home, "acro.h8d"))   # (HDOS writes on the disk it mounts)
    for key, var in (("00010100.key", "NAME"), ("00010115.key", "ROOM")):
        if os.environ.get(var):
            open(os.path.join(keys, key), "w").write(os.environ[var])
    syms = symbols(mapfile)
    machine = H89(home, os.path.join(home, "acro.h8d"))

    def sym(name):
        base, _plus, off = name.partition("+")
        addr = syms["_" + base] if "_" + base in syms else syms[base]
        return addr + (int(off, 0) if off else 0)

    def byte(name):
        return machine.mem(sym(name), 1)[0]

    def word(name):
        pair = machine.mem(sym(name), 2)
        return pair[0] | pair[1] << 8

    def frames():
        return word("frame_count")

    def wait(count):
        until = (frames() + count) & 0xFFFF
        while True:
            left = (until - frames()) & 0xFFFF
            if left == 0 or left >= 0x8000:
                return
            machine.step("wait %d" % max(10, min(left * 16, 500)))

    def settle():
        """till the screen is all sent, and stays so"""
        for _ in range(200):
            sent = word("tx_count")
            if byte("h89_idle"):
                wait(3)
                if byte("h89_idle") and word("tx_count") == sent:
                    return
            else:
                machine.step("wait 30")

    def cells(name):
        for _ in range(8):
            settle()
            sent = word("tx_count")
            ptrs = machine.mem(sym("h19_row"), 50)
            ptrs = [ptrs[idx] | ptrs[idx + 1] << 8 for idx in range(0, 50, 2)]
            low = min(ptrs)
            data = machine.mem(low, 2000)
            machine.step("wait 50")             # (the picture is the frame last published)
            machine.step("ppm " + os.path.join(out, name + ".ppm"))
            if word("tx_count") == sent:
                break
        else:
            print("text %s: it never stood still" % name)
        with open(os.path.join(out, name + ".mem"), "wb") as fil:
            for ptr in ptrs:
                fil.write(bytes(data[ptr - low:ptr - low + 80]))

    def say(text, gap):
        esc = {"\\": "\\\\"}
        if not gap:
            machine.step("type " + "".join(esc.get(char, char) for char in text))
            return
        for char in text:
            machine.step("type " + ("\\x20" if char == " " else esc.get(char, char)))
            machine.step("wait %d" % (gap * 16))

    gap = int(os.environ.get("KEYGAP", "5"))
    names = {"ret": "return", "esc": "esc", "bs": "backspace", "up": "up", "down": "down"}
    code = 0
    try:
        boot(machine, home, disk)
        began = time.time()
        while frames() < 10 or not byte("h89_idle"):
            if time.time() - began > 60:
                print("\n".join(machine.step("screen")))
                raise SystemExit("h89sim: the game never started")
            machine.step("wait 100")
        for line in open(script):
            line = line.rstrip("\n")
            if not line.strip() or line.startswith("#"):
                continue
            cmd, _sp, rest = line.partition(" ")
            args = rest.split()
            if cmd == "wait":
                wait(int(args[0]))
            elif cmd == "ms":
                machine.step("wait " + args[0])
            elif cmd == "until":
                limit = int(args[2]) if len(args) > 2 else 3600
                until = (frames() + limit) & 0xFFFF
                while byte(args[0]) != int(args[1], 0):
                    if ((frames() - until) & 0xFFFF) < 0x8000:
                        print("until %s never became %s" % (args[0], args[1]))
                        cells("stuck")
                        code = 2
                        return code
                    machine.step("wait 50")
            elif cmd in ("say", "roll"):
                say(rest, gap if cmd == "say" else 0)
            elif cmd in names:
                machine.step("key " + names[cmd])
                machine.step("wait 60")
            elif cmd == "key":
                machine.step("key " + rest)
                machine.step("wait 60")
            elif cmd == "answer":
                state = machine.mem(sym("st"), 32)
                count, first = state[OFF["O_NLET"]], OFF["O_LETTERS"]
                say(" ".join(WORDS[chr(octet)] for octet in state[first:first + count]), 2)
                machine.step("key return")
            elif cmd == "text":
                cells(rest)
            elif cmd == "shot":
                machine.step("wait 50")
                machine.step("ppm " + os.path.join(out, rest + ".ppm"))
            elif cmd == "screen":
                open(os.path.join(out, rest + ".scr"), "w").write("\n".join(machine.step("screen")) + "\n")
            elif cmd == "busy":
                from_frame, sent = frames(), word("tx_count")
                settle()
                print("busy %s: %d frames, %d bytes (3 frames of it waiting)"
                      % (rest, (frames() - from_frame) & 0xFFFF, (word("tx_count") - sent) & 0xFFFF))
            elif cmd == "echo":
                took = []
                for char in rest:
                    sent = word("tx_count")
                    from_frame = frames()
                    machine.step("type " + ("\\x20" if char == " " else char))
                    while word("tx_count") == sent and len(took) < 99:
                        machine.step("wait 3")
                        if ((frames() - from_frame) & 0xFFFF) > 60:
                            break
                    took.append((frames() - from_frame) & 0xFFFF)
                    machine.step("wait 100")
                print("echo: frames to each key's letter: " + " ".join(map(str, took)))
            elif cmd == "rate":
                machine.step("debug poke 0x%X 0" % sym("h89_stall"))
                from_frame, sent, passes = frames(), word("tx_count"), 0
                last = byte("inp_passes")
                while ((frames() - from_frame) & 0xFFFF) < int(args[0]):
                    machine.step("wait 200")
                    here = byte("inp_passes")
                    passes += (here - last) & 0xFF
                    last = here
                took = (frames() - from_frame) & 0xFFFF
                print("rate: %d passes in %d frames, the longest %d, %d bytes to the terminal"
                      % (passes, took, byte("h89_stall"), (word("tx_count") - sent) & 0xFFFF))
            elif cmd == "peek":
                print("peek %s %s" % (args[0], " ".join("%02X" % octet for octet in machine.mem(
                    sym(args[0]), int(args[1]) if len(args) > 1 else 1))))
            elif cmd == "poke":
                machine.step("debug poke 0x%X %d" % (sym(args[0]), int(args[1], 0)))
            elif cmd == "guard":
                print("guard: the longest pass %d jiffies" % byte("h89_stall"))
                if HDOS:
                    stack = machine.mem(0x2280, 512)
                    untouched = next((idx for idx, octet in enumerate(stack) if octet != 0xE5), 512)
                    print("guard: %d bytes of the stack's 512 never used" % untouched)
            else:
                raise SystemExit("h89sim: what is `%s`?" % line)
        return code
    finally:
        try:
            machine.proc.stdin.close()
            machine.proc.wait(timeout=20)
        except Exception:
            machine.proc.kill()


OFF = {}
for text in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../src/proto.h")):
    pair = re.match(r"#define (O_\w+)\s+(\d+)", text)
    if pair:
        OFF[pair.group(1)] = int(pair.group(2))
sys.exit(main())
