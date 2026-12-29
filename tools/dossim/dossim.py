#!/usr/bin/env python3
"""dossim.py -- drive FujiAcro's ACRO.EXE in MAME from a scenario (FujiNet
Golf's tools/dossim).

usage: dossim.py EXE MAPFILE SCENARIO OUTDIR

Boots a DOS disk (DOSSIM_BOOT, default the rig's fn-dos21.img) in MAME's
IBM PC with CGA (DOSSIM_MACHINE=ibm5150, the default), or its PCjr
(ibmpcjr; DOSSIM_RAM, 128K there), with the program and an AUTOEXEC.BAT
that runs it copied on; no window, as fast as it goes. Waits for the
program's start, then plays the scenario, one command a line; times are in
frames of the game's clock:

    wait N                      let N frames pass
    mwait N                     let N of MAME's frames pass (after the program exits)
    khold KEY | khold           hold a key of MAME's keyboard (its field name,
                                e.g. "KP 6 (Right)"), or let go
    snap NAME                   save OUTDIR/NAME.png
    say TEXT                    TEXT typed on MAME's keyboard as fast as it goes, and
                                waited for ("\n" ENTER)
    ret / esc / bs / up / down  those keys
    answer                      a phrase for the letters in st, and ENTER
    text NAME                   the screen's 4000 bytes to OUTDIR/NAME.mem, and snap
                                NAME (text.py makes NAME.txt of it)
    passes N FILE SYMBOL        N of MAME's frames, the byte after each to OUTDIR/FILE
    key CHAR|NUM                type a key (ENTER = 13, ESC = 27); it waits 2 game
                                frames after, so a key that ends the program (ESC
                                at the title) never returns: the run ends at its
                                timeout, with OUTDIR/timeout.png the screen then
    peek SYMBOL [N]             print N bytes at a symbol (from the map)
    stack                       how much of the stack was never used
    pc N                        print the CPU's CS:IP for N frames, then quit
                                (DOSSIM_EARLYPC=F: every 10th frame from MAME
                                frame F, before the program is found)
    trace FILE | trace off      log every instruction to OUTDIR/FILE (slow)
    type TEXT                   type on the real keyboard (\\n ENTER, \\s space)
    poke SYMBOL VALUE
    until SYMBOL OFF VALUE [N]  let frames pass till the byte at SYMBOL + OFF is VALUE
                                (N: for N frames at most, 32000 or fewer, then say so
                                and go on)
    untilne SYMBOL OFF VALUE [N]  ...till it is not
    joy PORT VALUE              hold an analog input of MAME's at VALUE (1-255, 128 the
                                middle), its port named by its tag's end: x1, y1 joystick
                                1 (on DOSSIM_MAMEARGS="-isa5 sblaster1_0": a game port;
                                the fields' names change with the machine's devices)
    dump FILE SEG LEN           LEN bytes of memory at SEG:0 (B800 the CGA's
                                screen, A000 the VGA's, 1800 a 128K PCjr's 16
                                colours) to OUTDIR/FILE
    dumpsym FILE SYMBOL LEN     LEN bytes at a DGROUP symbol to OUTDIR/FILE

Symbols are DGROUP offsets from the wlink map (build/msdos/acro.map);
DGROUP is wherever DOS loaded the program, so it is taken from the CPU's DS
once plat_init has written 3C C3 into plat_mark. DOSSIM_NOFN=1 boots
without CONFIG.SYS (no FUJINET.SYS: the program answers INT F5h itself).
DOSSIM_AUTOEXEC replaces the AUTOEXEC.BAT's line that runs the program
("\\n" between lines: GSEL, or another program that hands over).
DOSSIM_FILES puts more files on the disk, under their own names.
DOSSIM_MACHINE=ibmpcjr is the PCjr, DOSSIM_MAMEARGS="-isa1 vga" a VGA. MAME
0.289's PCjr does not boot: MAME=a folder with `mame` linked to
~/Workspace/mame/mamed (0.263) and its roms, with DOSSIM_RAMOPT=-ramsize
DOSSIM_RAM=128K. DOSSIM_SEG=B000: `text` reads a monochrome card's screen.

Against a FujiNet: DOSSIM_FUJINET=127.0.0.1:PORT connects the serial port
(a null modem) to a fujinet-pc (RS232 build) listening for BoIP there; the
boot disk's CONFIG.SYS must load FUJINET.SYS for that port and speed, and
DOSSIM_BAUD (default 9600) sets the null modem's to match. The PC's port is
MAME's -isa2:com:serport0 (COM1); DOSSIM_SERSLOT=-com1 for an older MAME.
"""
import os
import re
import shutil
import subprocess
import sys

MAME = os.environ.get("MAME", os.path.expanduser("~/Workspace/mame"))
BOOT = os.environ.get("DOSSIM_BOOT", os.path.expanduser(
    "~/Vintage/IBM 5160 PCXT/fn-dos21.img"))


def symbols(mapfile):
    """DGROUP offsets: the map's `seg:off  _name` lines in the data group."""
    text = open(mapfile).read()
    syms = {}
    for seg, off, name in re.findall(r"^([0-9a-f]{4}):([0-9a-f]{4})[+*]?\s+(_\w+)\s*$", text, re.M):
        syms.setdefault(name[1:], int(off, 16))
    return syms


# MAME's RS232_BAUD_* (src/devices/bus/rs232/rs232.h)
BAUDS = {9600: 0x07, 19200: 0x09, 38400: 0x0b, 57600: 0x0c, 115200: 0x0d}

# the keys with no letter, as MAME's natural keyboard names them
KEYS = {"ret": "\n", "bs": "{BACKSPACE}"}
# ...and those it does not: their fields' names, or how they end
MATRIX = {"esc": "esc", "up": "up", "down": "down"}


def make_disk(exe, out):
    disk = os.path.join(out, "boot.img")
    shutil.copy(BOOT, disk)
    subprocess.run(["mdel", "-i", disk, "::AUTOEXEC.BAT"], capture_output=True)
    if os.environ.get("DOSSIM_NOFN"):
        subprocess.run(["mdel", "-i", disk, "::CONFIG.SYS"], capture_output=True)
    bat = os.path.join(out, "autoexec.bat")
    # DOSSIM_AUTOEXEC: other lines (\n between them); DOSSIM_PROG: the
    # program's name on the disk 
    prog = os.environ.get("DOSSIM_PROG", "ACRO")
    lines = os.environ.get("DOSSIM_AUTOEXEC", prog).split("\\n")
    open(bat, "wb").write(("@ECHO OFF\r\n" + "".join(l + "\r\n" for l in lines)).encode())
    subprocess.run(["mcopy", "-o", "-i", disk, bat, "::AUTOEXEC.BAT"], check=True)
    subprocess.run(["mcopy", "-o", "-i", disk, exe, "::" + prog + ".EXE"], check=True)
    for f in os.environ.get("DOSSIM_FILES", "").split():
        subprocess.run(["mcopy", "-o", "-i", disk, f,
                        "::" + os.path.basename(f).upper()], check=True)
    return disk


def main():
    exe, mapfile, scen, out = sys.argv[1:5]
    out = os.path.abspath(out)
    os.makedirs(out, exist_ok=True)
    syms = symbols(mapfile)
    sym = lambda n: syms[n]
    steps = []
    for line in open(scen):
        line = line.strip() if line.startswith("say ") else line.split("#")[0].strip()
        if not line:
            continue
        w = line.split()
        c = w[0]
        if c == "wait":
            steps.append(("wait", int(w[1])))
        elif c == "khold":
            steps.append(("khold", line.split(None, 1)[1] if len(w) > 1 else ""))
        elif c == "mwait":
            steps.append(("mwait", int(w[1])))
        elif c == "snap":
            steps.append(("snap", w[1]))
        elif c == "say":
            steps.append(("say", line.split(None, 1)[1].replace("\\n", "\n")))
        elif c in KEYS:
            steps.append(("say", KEYS[c]))
        elif c in MATRIX:
            steps.append(("tap", MATRIX[c]))
        elif c == "answer":
            steps.append(("answer", sym("st")))
        elif c == "text":
            steps.append(("dump", os.path.join(out, w[1] + ".mem"),
                          int(os.environ.get("DOSSIM_SEG", "B800"), 16) * 16, 4000))
            steps.append(("snap", w[1]))
        elif c == "passes":
            steps.append(("passes", int(w[1]), os.path.join(out, w[2]), sym(w[3])))
        elif c == "key":
            k = int(w[1]) if w[1].isdigit() and len(w[1]) > 1 else ord(w[1][0])
            steps.append(("poke", sym("inp_hook_key"), k))
            steps.append(("wait", 2))
        elif c == "peek":
            steps.append(("peek", w[1], sym(w[1]), int(w[2]) if len(w) > 2 else 1))
        elif c == "trace":
            steps.append(("trace", w[1]))
        elif c == "stack":
            steps.append(("stack", sym("_STACKLOW")))
        elif c == "type":
            steps.append(("type", line.split(None, 1)[1].replace("\\n", "\n").replace("\\s", " ")))
        elif c == "pc":
            steps.append(("pc", int(w[1]) if len(w) > 1 else 1))
        elif c == "poke":
            steps.append(("poke", sym(w[1]), int(w[2], 0)))
        elif c == "joy":
            fld, val = line.split(None, 1)[1].rsplit(None, 1)
            steps.append(("joy", fld, int(val)))
        elif c in ("until", "untilne"):
            if len(w) > 4 and int(w[4]) > 32000:    # (the game's clock is 16 bits)
                sys.exit("until: 32000 frames at most: " + line)
            steps.append(("until", sym(w[1]) + int(w[2], 0), int(w[3], 0), int(c == "untilne"),
                          int(w[4]) if len(w) > 4 else 0))
        elif c == "dump":
            steps.append(("dump", os.path.join(out, w[1]), int(w[2], 16) * 16, int(w[3], 0)))
        elif c == "dumpsym":
            steps.append(("dumpsym", os.path.join(out, w[1]), sym(w[2]), int(w[3], 0)))
        else:
            sys.exit("unknown command: " + line)

    lua = ["local steps = {"]
    for s in steps:
        if s[0] == "poke":
            lua.append('{"poke", %d, %d},' % (s[1], s[2]))
        elif s[0] == "wait":
            lua.append('{"wait", %d},' % s[1])
        elif s[0] == "khold":
            lua.append('{"khold", "%s"},' % s[1])
        elif s[0] == "mwait":
            lua.append('{"mwait", %d},' % s[1])
        elif s[0] == "snap":
            lua.append('{"snap", "%s"},' % s[1])
        elif s[0] == "peek":
            lua.append('{"peek", "%s", %d, %d},' % (s[1], s[2], s[3]))
        elif s[0] == "pc":
            lua.append('{"pc", %d},' % s[1])
        elif s[0] == "type":
            lua.append('{"type", %s},' % ('"' + s[1].replace('"', '\\"').replace("\n", "\\n") + '"'))
        elif s[0] == "say":
            lua.append('{"say", [==[%s]==], %s},' % (s[1].replace("\n", "{ENTER}") if s[1] != "\n" else "{ENTER}", "true"))
        elif s[0] == "tap":
            lua.append('{"tap", "%s"},' % s[1])
        elif s[0] == "answer":
            lua.append('{"answer", %d},' % s[1])
        elif s[0] == "passes":
            lua.append('{"passes", %d, "%s", %d},' % s[1:])
        elif s[0] == "stack":
            lua.append('{"stack", %d},' % s[1])
        elif s[0] == "trace":
            f = "off" if s[1] == "off" else os.path.join(out, s[1])
            lua.append('{"trace", "%s"},' % f)
        elif s[0] == "until":
            lua.append('{"until", %d, %d, %d, %d},' % s[1:])
        elif s[0] == "joy":
            lua.append('{"joy", "%s", %d},' % s[1:])
        elif s[0] in ("dump", "dumpsym"):
            lua.append('{"%s", "%s", %d, %d},' % s)
    lua.append("}")
    lua.append("""
local fc_off = %d
local hook_off = %d
local out = "%s"
local cpu = manager.machine.devices[":maincpu"]
local mem = cpu.spaces["program"]
local ds = nil
local i = 1
local wait_until = nil
local frames = 0
local pcdump = 0
local held = nil
local early = %d
local baud = %d
local function a(off) return ds * 16 + off end
local joyhold = {}
local fast = %d == 1
local posted = false
local pcount = 0
local ptrace = nil
local tapped = nil
local tap_until = 0
-- a key by its name in MAME ("Esc", "Up", "8/Up", "KP 8 (Up)"), down for four frames
local function key_field(k)
  for tag, port in pairs(manager.machine.ioport.ports) do
    for name, f in pairs(port.fields) do
      local n = name:lower()
      if f.type_class == "keyboard" and (n == k or n == "cursor " .. k or n:find("[(/ ]" .. k .. "[)]?$")) then return f end
    end
  end
end
local answers = { "Angry", "Bears", "Can", "Dance", "Every", "Friday", "Giggling", "Happily", "In", "Jazz", "Kilts", "Long",
  "Moonlit", "Nights", "Over", "Purple", "Quiet", "Rivers", "Singing", "To", "Unusual", "Violins", "With",
  "Xylophone", "Yodeling", "Zebras" }
-- typed on the machine's keyboard; true when it is all in
local function typed(t)
  local kb = manager.machine.natkeyboard
  if not posted then kb.in_use = true; kb:post_coded(t); posted = true; return false end
  if kb.is_posting then return false end
  posted = false
  return true
end
emu.register_frame_done(function()
  frames = frames + 1
  for _, h in pairs(joyhold) do h[1]:set_value(h[2]) end   -- (each frame: the host's input would put it back)
  -- the self-test as fast as it goes, till the BIOS boots the disk (INT 19h
  -- reads the boot sector to 0000:7C00): then real time, for the FujiNet
  if fast then
    if frames == 1 then manager.machine.video.throttled = false end
    if mem:read_u16(0x7DFE) == 0xAA55 or mem:read_u8(0x7C00) == 0xEB then
      fast = false; manager.machine.video.throttled = true
      print("BOOT mame frame " .. frames)
    end
  end
  if frames == 1 and baud >= 0 then
    -- the null modem's speed (MAME's RS232_BAUD_* codes)
    for tag, port in pairs(manager.machine.ioport.ports) do
      if tag:find("null_modem:RS232_[RT]XBAUD") then
        for name, field in pairs(port.fields) do field.user_value = baud end
      end
    end
  end
  if frames > 60 * %d then
    manager.machine.video:snapshot()
    local f = io.open(out .. "/snaps.txt", "a"); f:write("timeout\\n"); f:close()
    print("TIMEOUT"); manager.machine:exit()
  end
  if pcdump > 0 then
    print(string.format("PC %%04X:%%04X DS %%04X", cpu.state["CS"].value, cpu.state["IP"].value, cpu.state["DS"].value))
    pcdump = pcdump - 1
    if pcdump == 0 then manager.machine:exit() end
    return
  end
  if early > 0 and frames >= early and frames < early + 3000 and frames %% 10 == 0 then
    print(string.format("EPC %%04X:%%04X DS %%04X F5 %%04X:%%04X", cpu.state["CS"].value, cpu.state["IP"].value, cpu.state["DS"].value, mem:read_u16(0x3D6), mem:read_u16(0x3D4)))
  end
  if ds == nil then
    -- plat_init writes 3C C3 into plat_mark: DS then is DGROUP
    local d = cpu.state["DS"].value
    if mem:read_u8(d * 16 + hook_off) == 0x3C and mem:read_u8(d * 16 + hook_off + 1) == 0xC3 then
      ds = d
      print(string.format("DGROUP %%04X (mame frame %%d)", ds, frames))
    else return end
  end
  local now = mem:read_u16(a(fc_off))
  while i <= #steps do
    local s = steps[i]
    if s[1] == "khold" then
      if held then held:set_value(0); held = nil end
      if s[2] ~= "" then
        for tag, port in pairs(manager.machine.ioport.ports) do
          local f = port.fields[s[2]]
          if f then held = f end
        end
        if held then held:set_value(1) else print("NOKEY " .. s[2]) end
      end
      i = i + 1
    elseif s[1] == "mwait" then
      if wait_until == nil then wait_until = frames + s[2] end
      if frames >= wait_until then wait_until = nil; i = i + 1 else return end
    elseif s[1] == "say" then
      if typed(s[2]) then i = i + 1 else return end
    elseif s[1] == "tap" then
      if tapped == nil then
        tapped = key_field(s[2])
        if tapped == nil then print("NOKEY " .. s[2]); i = i + 1; return end
        tapped:set_value(1); tap_until = frames + 4
      end
      if frames < tap_until then return end
      if frames == tap_until then tapped:set_value(0) end
      if frames < tap_until + 4 then return end
      tapped = nil; i = i + 1
    elseif s[1] == "answer" then
      if not s[3] then
        local t = {}
        for k = 0, mem:read_u8(a(s[2]) + 7) - 1 do t[#t + 1] = answers[mem:read_u8(a(s[2]) + 8 + k) - 64] end
        s[3] = table.concat(t, " ") .. "{ENTER}"
      end
      if typed(s[3]) then i = i + 1 else return end
    elseif s[1] == "passes" then
      if ptrace == nil then ptrace = io.open(s[3], "a"); pcount = 0 end
      ptrace:write(mem:read_u8(a(s[4])) .. "\\n"); pcount = pcount + 1
      if pcount < s[2] then return end
      ptrace:close(); ptrace = nil; i = i + 1
    elseif s[1] == "wait" then
      if wait_until == nil then wait_until = now + s[2] end
      if ((now - wait_until) & 0xFFFF) < 0x8000 then wait_until = nil; i = i + 1 else return end
    elseif s[1] == "poke" then
      mem:write_u8(a(s[2]), s[3]); i = i + 1
    elseif s[1] == "snap" then
      manager.machine.video:snapshot()
      print("SNAP " .. s[2] .. " game frame " .. now .. " mame frame " .. frames)
      local f = io.open(out .. "/snaps.txt", "a"); f:write(s[2] .. "\\n"); f:close()
      i = i + 1
      return
    elseif s[1] == "type" then
      manager.machine.natkeyboard:post(s[2]); i = i + 1
    elseif s[1] == "trace" then
      if s[2] == "off" then manager.machine.debugger:command("trace off")
      else manager.machine.debugger:command("trace " .. s[2] .. ",0") end
      i = i + 1
    elseif s[1] == "pc" then
      pcdump = s[2]; i = i + 1; return
    elseif s[1] == "stack" then
      local lo = mem:read_u16(a(s[2]))
      local n = 0
      while mem:read_u8(a(lo) + n) == 0xA5 do n = n + 1 end
      print("STACK never used: " .. n .. " bytes (mame frame " .. frames .. ")")
      i = i + 1
    elseif s[1] == "joy" then
      local done = false
      for tag, port in pairs(manager.machine.ioport.ports) do
        if tag:sub(-(#s[2] + 1)) == ":" .. s[2] then
          for name, f in pairs(port.fields) do joyhold[tag] = {f, s[3]}; done = true end
        end
      end
      if not done then print("NOJOY " .. s[2]) end
      i = i + 1
    elseif s[1] == "until" then
      local hit = mem:read_u8(a(s[2])) == s[3]
      if s[4] == 1 then hit = not hit end
      if hit then
        wait_until = nil; i = i + 1
      elseif s[5] > 0 then
        if wait_until == nil then wait_until = now + s[5] end
        if ((now - wait_until) & 0xFFFF) < 0x8000 then
          print("UNTIL gave up after " .. s[5] .. " frames (step " .. i .. ")")
          wait_until = nil; i = i + 1
        else return end
      else return end
    elseif s[1] == "dump" or s[1] == "dumpsym" then
      local at = s[3]
      if s[1] == "dumpsym" then at = a(s[3]) end
      local f = io.open(s[2], "wb")
      local t = {}
      for k = 0, s[4] - 1 do
        t[#t + 1] = string.char(mem:read_u8(at + k))
        if #t == 4096 then f:write(table.concat(t)); t = {} end
      end
      f:write(table.concat(t)); f:close()
      print("DUMP " .. s[2] .. " game frame " .. now)
      i = i + 1
    elseif s[1] == "peek" then
      local t = {}
      for k = 0, s[4] - 1 do t[#t + 1] = string.format("%%02X", mem:read_u8(a(s[3]) + k)) end
      print("PEEK " .. s[2] .. " " .. table.concat(t, " ") .. "  (mame frame " .. frames .. ")")
      i = i + 1
    end
  end
  manager.machine:exit()
end, "dossim")
""" % (sym("frame_count"), sym("plat_mark"), out, int(os.environ.get("DOSSIM_EARLYPC", "0")),
       BAUDS.get(int(os.environ.get("DOSSIM_BAUD", "9600")), -1),
       1 if os.environ.get("DOSSIM_FUJINET") else 0,
       int(os.environ.get("DOSSIM_SECONDS", "600"))))
    luafile = os.path.join(out, "scenario.lua")
    open(luafile, "w").write("\n".join(lua))
    snapdir = os.path.join(out, "raw")
    subprocess.run(["rm", "-rf", snapdir, os.path.join(out, "snaps.txt")])
    cfgdir = os.path.join(out, "cfg")
    os.makedirs(cfgdir, exist_ok=True)
    if "mda" in os.environ.get("DOSSIM_MAMEARGS", ""):      # the board's switches: a monochrome card
        open(os.path.join(cfgdir, "ibm5150.cfg"), "w").write(
            '<?xml version="1.0"?>\n<mameconfig version="10"><system name="ibm5150"><input>'
            '<port tag=":mb:DSW0" type="DIPSWITCH" mask="48" defvalue="32" value="48"/>'
            '</input></system></mameconfig>\n')
    machine = os.environ.get("DOSSIM_MACHINE", "ibm5150")
    disk = make_disk(os.path.abspath(exe), out)
    flop = "-flop" if machine == "ibmpcjr" else "-flop1"
    # (the 5150's memory switches stay at MAME's default: 128K there is a
    # POST error 201; a CGA's screen isn't in main memory anyway)
    ram = os.environ.get("DOSSIM_RAM", "128k" if machine == "ibmpcjr" else "")
    # MAME 0.289+ makes the PCjr's memory a slot (-ram 128k); before that it
    # was -ramsize 128K (DOSSIM_RAMOPT=-ramsize for an older MAME)
    ramopt = os.environ.get("DOSSIM_RAMOPT", "-ram")
    cmd = ["./mame", machine, "-rompath", "roms", flop, disk] + \
          ([ramopt, ram] if ram else []) + [
           "-video", "none", "-sound", "none", "-nothrottle", "-snapshot_directory", snapdir,
           "-cfg_directory", cfgdir, "-nvram_directory", os.path.join(out, "nvram"),
           "-autoboot_script", luafile, "-skip_gameinfo"]
    cmd += os.environ.get("DOSSIM_MAMEARGS", "").split()   # e.g. "-isa1 ega"
    if os.environ.get("DOSSIM_FUJINET"):   # host:port of a fujinet-pc's BoIP
        slot = "-serport" if machine == "ibmpcjr" else \
            os.environ.get("DOSSIM_SERSLOT", "-isa2:com:serport0")
        cmd += [slot, "null_modem", "-bitb", "socket." + os.environ["DOSSIM_FUJINET"]]
        cmd.remove("-nothrottle")       # the server's clock is real time
    if os.environ.get("DOSSIM_REALTIME"):
        cmd.remove("-nothrottle")
    if any(x[0] == "trace" for x in steps):
        cmd[2:2] = ["-debug", "-debugger", "none"]
    if os.environ.get("DOSWAV"):        # record the sound: DOSWAV=out.wav
        k = cmd.index("-sound")
        cmd[k + 1] = "sdl"              # (into the file, not the speakers)
        cmd += ["-wavwrite", os.path.abspath(os.environ["DOSWAV"])]
    r = subprocess.run(cmd, cwd=MAME, env=dict(os.environ, SDL_AUDIODRIVER="dummy"), capture_output=True, text=True,
                       timeout=int(os.environ.get("DOSSIM_SECONDS", "600")) + 300)
    if os.environ.get("DOSSIM_VERBOSE"):
        print(r.stdout, r.stderr)
    for line in r.stdout.splitlines():
        if line.startswith(("PEEK", "SNAP", "PC ", "EPC", "BOOT", "DGROUP", "TIMEOUT", "STACK", "NOKEY", "DUMP", "NOJOY", "UNTIL")):
            print(line)
    names = []
    if os.path.exists(os.path.join(out, "snaps.txt")):
        names = open(os.path.join(out, "snaps.txt")).read().split()
    sd = os.path.join(snapdir, machine)
    shots = sorted(os.listdir(sd)) if os.path.isdir(sd) else []
    for n, f in zip(names, shots):
        os.replace(os.path.join(sd, f), os.path.join(out, n + ".png"))
        print(os.path.join(out, n + ".png"))


if __name__ == "__main__":
    main()
