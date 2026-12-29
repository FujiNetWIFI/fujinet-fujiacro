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

`src/` is shared by the clients to come (`net.c` the link, `play.c` the game's screen,
`menus.c`, `appkey.c`); `src/atari/` is the machine: `scr.c` and `dsp.s` the text screen,
`input.c` the keyboard, `nstream.s` FujiNet's netstream, `snd.s` the sounds.

Tests: `tools/atarisim/rig.sh SCRIPT OUTDIR` plays a script live against a private server and
fujinet-pc, on a cycle-exact emulator (`make -C tools/atarisim lib asim`) or FujiNet Go Atari
800's core (`GO=1`, `make -C tools/atarisim gorun`). `text.py` prints the screens it saved,
`topng.py` makes pictures of them, `dlicheck.py -log` checks where the display's interrupts
land, `badlink.py` is a line that is cut and garbled.

## Where it runs

The server is `acrod.service` on fujinet.online:9917 (`server/acrod.service`, `server/install.sh`);
the Atari disk is `tnfs://apps.irata.online/fujiacro/atari/acro.atr`, built with
`SERVER=fujinet.online:9917`.
