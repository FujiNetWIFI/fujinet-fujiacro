# FujiAcro

An online word game for FujiNet machines. The server deals 3 to 7 letters,
everyone writes a phrase to fit them, and everyone votes, in the same place they
chat. First to 30 points wins.

    make server
    build/acrod                                      # rooms on port 9917
    build/acroterm -room room1 -name ANN localhost:9917

`acroterm -shape 40` (32, 20, 16) shows the game as a smaller screen would.
In the terminal: ^P and ^N scroll the chat, ^D leaves.

The wire is in [docs/PROTOCOL.md](docs/PROTOCOL.md); pictures of the game screen
on each machine are in [docs/look](docs/look).

## The Atari client

`make atari SERVER=host:9917` makes `r2r/atari/acro.atr` (48K 400/800 and up, XL/XE;
needs the `defoogi` container). The server's address is remembered in `gen/server`
(`localhost:9917` at first); a room picked in the FujiNet lobby overrides it.

Keys: Return sends, Back Space deletes, Esc clears the line (twice on an empty one: leave the
room). Control-up and Control-down, or the joystick, look back through the chat.

## The Apple II client

`make apple2 SERVER=host:9917` makes `r2r/apple2/acro.po`, a ProDOS disk for any Apple II with
64K. A II or II+ shows capitals only; with no Mockingboard the sounds are the speaker's.

Keys: the left arrow or DELETE deletes, the up and down arrows (Control-K and Control-J on a II+)
look back through the chat, Esc is as on the Atari and quits at the title.

## The CoCo client

`make coco SERVER=host:9917` makes `r2r/coco/acro.dsk`, one disk for the CoCo 1/2 (32K) and the
CoCo 3 (cmoc, lwtools and toolshed's decb on the host). `RUNM"ACRO"` picks the program: 32 columns
in black and white, or the CoCo 3's own 40 columns in color.

Keys: SHIFT makes capitals, the left arrow deletes, up and down look back through the chat, BREAK
is as Esc on the Atari; CLEAR on a CoCo 3 changes between the RGB and composite monitor's colors.

## The MS-DOS client

`make msdos SERVER=host:9917` makes `r2r/msdos/acro.img`, a 360K disk with `ACRO.EXE` for any PC,
PCjr or Tandy 1000 with FUJINET.SYS or the FujiNet card (Open Watcom, in the `defoogi` container):
80 columns in color on a CGA, EGA or VGA, in black and white on a monochrome card or after
`MODE BW80`.

Keys: Backspace, Del or the left arrow deletes, up, down and the page keys look back through the
chat, Esc is as on the Atari and goes to the FujiNet lobby at the title.

## The ADAM client

`make adam SERVER=host:9917` makes `r2r/adam/acro.ddp`, a data pack, and `acro.dsk`, the same on a
disk (z88dk's zsdcc, in the `defoogi` container): 32 columns in color. It wants `fujinet-lib-experimental`
beside this folder (`FNLIB_EXP`).

Keys: DELETE, BACKSPACE or the left arrow deletes, up and down look back through the chat, ESC is as
on the Atari and goes to the FujiNet's CONFIG at the title. Controller 1's stick looks back too, and
its keypad types digits (`*` ESC, `#` RETURN).

## The ZX Spectrum client

`make zxspectrum SERVER=host:9917` makes `r2r/zxspectrum/acro.tap`, one tape for a 48K, 48K+, 128K, +2,
+2A or +3 with the FujiNet card (z88dk's zsdcc, in the `defoogi` container): 32 columns in color, the
sounds on the AY chip, or on a 48K's beeper. It wants `fujinet-lib` beside this folder (`FNLIB_ZX`).

Keys: CAPS SHIFT makes capitals (with 2 it locks them), SYMBOL SHIFT the marks printed in red, those of the E
mode too. DELETE or the left arrow deletes, up and down (or a Kempston joystick) look back through the
chat, BREAK or EDIT is as ESC on the Atari and goes to the FujiNet's CONFIG at the title.

## The Heathkit H89 client

`make h89 SERVER=host:9917` makes `r2r/h89-cpm/acro.h8d` (Heath CP/M 2.2.04) and `r2r/h89-hdos/acro.h8d`
(HDOS 2.0), data disks of 100K, and `make h89-boot` a CP/M disk that boots, `r2r/h89-cpm/acro-boot.h8d`
(z88dk's zsdcc, in the `defoogi` container). They want `fujinet-lib` beside this folder (`FNLIB_H89`),
the last also a built `fujinet-go-h89-desktop`. Run `ACRO`: 80 columns, one types on the terminal's 25th
line. The line's speed stays as it is set, 9600 baud or 19200.

Keys: BACK SPACE, DELETE or the keypad's 4 deletes, its 8 and 2 (the arrows) look back through the chat,
ESC is as on the Atari and goes back to CP/M or HDOS at the title. f1 turns the bell off and on, f5 or
ERASE draws the screen again.

## The Intellivision client

`make intv SERVER=host:9917` makes `r2r/intv/acro.rom` for the FujiNet cartridge: 20 columns. It is the
client again in IntyBASIC 1.5 and CP1610 assembly; it wants IntyBASIC's source beside this folder
(`IB_SRC`) and `as1600`.

On the keypad: T9, a key a letter, and the row under the line shows the words the keys can mean. While you
write a phrase it offers words that begin with the letter you need. The disc goes through them (down, up),
and to the right takes the whole word. 0 is a space, 1 the punctuation, CLEAR deletes (twice on an empty
line: leave), ENTER sends. The top or lower left button goes on to abc (a letter by pressing its key again)
and 123; a vote turns 123 on by itself. The disc looks back through the chat, the lower right button turns
the sound off. With an ECS its keyboard types too: the left arrow deletes, ESC leaves.

## The Odyssey 2 client

`make o2 SERVER=host:9917` makes `r2r/o2/acro.bin` for the FujiNet cartridge, on an Odyssey 2 or a PAL
Videopac G7000: 16 columns, capitals. It is the client again in 8048 assembly; it wants Macroassembler AS
(`ASL`, `P2BIN`: by default `~/asl/asl` and `~/asl/p2bin`). There is no Odyssey 2 cartridge board yet: it
has run in emulators only.

Keys: ENTER sends (between games: starts one), CLEAR deletes and repeats when held, twice on an empty line
leaves. The keyboard's multiply key first makes a mark of the next key. The stick looks back through the
chat, to the left or right shows the scores; its button turns the sound off and on.

`src/` is shared by the clients to come (`net.c` the link, `play.c` the game's screen,
`menus.c`, `appkey.c`); `src/atari/` is the machine: `scr.c` and `dsp.s` the text screen,
`input.c` the keyboard, `nstream.s` FujiNet's netstream, `snd.s` the sounds. `src/apple2/`
is the same for the Apple II, with `lowlevel.s` its clock and `nstrans.c` the link over SmartPort.
`src/coco/` has a screen for each (`scr2.c`, `scr3.c`), `plat.c` the clock and the keyboard's scan,
`snda.asm` the sounds, `nstrans.c` the link over DriveWire, `launch.asm` the program that picks.
`src/msdos/` has `scr.c` and `scra.asm` for the screen, `timer.asm` the clock, `spk.c` the speaker,
`nstrans.c` the link over FUJINET.SYS's serial port or INT F5h.
`src/adam/` has `scr.c` and `tms.asm` for the screen and the frame interrupt, `input.c` the keyboard and
the controller, `snd.asm` the sounds, `eoscall.asm` and `nstrans.c` the link over AdamNet.
`src/zxspectrum/` has `scr.c` and `row.asm` for the screen, `isr.asm` the frame interrupt, `input.c` and
`keys.asm` the keyboard, `snd.asm` the sounds, `card.asm`, `nstrans.c` and `nsta.asm` the link through the
card's mailbox.
`src/h89/` has `scr.c`, `h19.c` and `h19row.asm` for the screen (only what differs goes down the
terminal's line), `h89io.asm` the console and the clock, `fbport.c`, `nstrans.c` and `nsfast.asm` the link
through the card's port, `tpa.asm` HDOS's memory check.
`src/intv/` is its own program: `net.bas`, `play.bas` and `menus.bas` as the C files, `edit.bas` the typing,
`t9.asm` the dictionary's search (`tools/intv/words.txt`, packed by `mkdict.py`), `memory.bas` where all is.
`src/o2/` is its own program too, a file for each 2K page of code: `net.inc` the link, `chat.inc` the rows,
`play.inc`, `menu.inc`; `fixed.inc` draws the seven lines, `equ.inc` and `ram.inc` are where all is.

Tests: `tools/atarisim/rig.sh SCRIPT OUTDIR` plays a script live against a private server and
fujinet-pc, on a cycle-exact emulator (`make -C tools/atarisim lib asim`) or FujiNet Go Atari
800's core (`GO=1`, `make -C tools/atarisim gorun`). `text.py` prints the screens it saved,
`topng.py` makes pictures of them, `dlicheck.py -log` checks where the display's interrupts
land, `badlink.py` is a line that is cut and garbled.
`tools/a2rig/` is the same for the Apple II, on the core and FujiNet of a built
fujinet-go-apple2-desktop (`make -C tools/a2rig`); its `text` command writes the screen as text.
`tools/cocosim/` is the same for the CoCo, on MAME (`MACHINE=coco2b`, `coco3` or `coco3p`) and
fujinet-pc-coco. `tools/atarisim/runs.sh` runs several scripts of any of them at once.
`tools/dossim/` is the same for MS-DOS, on MAME (`VER=cga`, `vga`, `ega`, `mda` or `jr`) and
fujinet-pc-rs232; `86box.sh` and `isa.sh` time a build that plays by itself (`XFLAGS=-DBENCH`) on a
PC of the right speed, over the serial port and over the card's ROM.
`tools/adamsim/` is the same for the ADAM, on adamcore (`make -C tools/adamsim`) and fujinet-pc-adam; its
`guard` counts writes too fast for the video chip. `FAULT=hold` or `lose40` spoils the bus's replies, on a
fujinet-pc-adam built with `clrfault.patch`. `tools/adam/subscan.py` looks for a compare zsdcc loses.
`tools/zxsim/` is the same for the ZX Spectrum (`MODEL=48k` to `plus3`), on the core of a built
fujinet-go-spectrum-desktop and its FujiNet: it boots the tape through CONFIG, types on the key matrix, and
holds every cell of the screen to what the program meant.
`tools/h89sim/` is the same for the H89 (`H89_OS=hdos`, `FN0=1`), on a copy of the core of
fujinet-go-h89-desktop whose card and console port keep a real one's time (`pace/`; `STOCK=1`: the
desktop's own).
`tools/intvsim/` is the same for the Intellivision (`ECS=1`, `PAL=1`, `LOBBY=1` from the Lobby's ROM), on
jzIntv and fujinet-pc-rs232 (`make -C src/intv rig`); its `check` holds the screen to the one
`server/cmd/acrotap` makes from the same bytes.
`tools/o2rig/rig.sh` is the same for the Odyssey 2 (scenarios in `tools/o2sim/scenes`), on MAME
(`O2SIM_MACHINE=videopac`: PAL) or FujiNet Go Odyssey 2's core (`O2SIM_GO=1`, `tools/o2go/build.sh`);
`tools/o2sim/torn.py` looks for frames drawn while the chat was moving.

## Where it runs

The server is `acrod.service` on fujinet.online:9917 (`server/acrod.service`, `server/install.sh`);
the disks are `atari/acro.atr`, `apple2/acro.po`, `coco/acro.dsk`,
`msdos/acro.img`, `adam/acro.ddp`, `zxspectrum/acro.tap`, `h89/acro.h8d`,
`h89-hdos/acro.h8d`, `intv/acro.rom` and `o2/acro.bin` under `tnfs://apps.irata.online/fujiacro/`, built with
`SERVER=fujinet.online:9917`.
