# FujiAcro stream protocol (version 1)

One TCP connection per client, port 9917. The constants are in
`server/internal/proto/`; `make proto` writes them as `src/proto.h`.
Multi-byte numbers are little-endian. The framing and the flow control are
FujiNet Golf's.

The server owns the rules, the clock, the bots and the talk. It sends each
client two things: a small **STATE** (letters, clock, scores) and the chat as
**rows already broken to that client's width**. A client never wraps text.

## Framing

Every frame is COBS-encoded and ends in a `0` byte. Decoded, it is

    type, payload..., sum1, sum2

`sum1`/`sum2` are Fletcher-16 (mod 255) over type and payload. A decoded frame
is at most 128 bytes. A receiver that loses or garbles a byte drops that frame
and finds the next at the next `0`; a client then sends `R`.

## Flow control

At most 192 encoded bytes are in flight to a client. It reports the bytes it
has taken, mod 256, at least every 48 (`C`). After a second of silence it sends
a quiet credit (`C` with a second byte of 1): if the server has sent nothing for
half a second either, it takes the client's count for its own, so bytes lost on
the way do not shrink the window for good. A client must do this.
The server drops a client it has not heard from for 35 seconds.

## Client to server

- `H` hello, 24 bytes (below): sit down in a room, or watch.
- `T` list the rooms (payload 1: the dev rooms).
- `A` seq, act, args: an action. seq is never 0; a repeated seq is acknowledged
  and not applied again. The commit that answers carries the seq.
- `R` taken, row16: something was lost. The STATE whole again, and the chat from
  row number row16, the next one the client lacks.
- `C` taken (, 1): credit.
- `P` keepalive, answered with a commit.
- `B` leave and hang up.
- `G` row16, n, up: n old rows again, from row16 on, or (up 1) from there up. For
  a client that keeps few. What the server no longer has (it keeps 128 rows) or
  has not sent yet does not come.

### HELLO

- 0 version; 1 flags (1: watch only)
- 2-9 room id; 10-17 name (A-Z 0-9 - _); both NUL padded
- 18-19 two bytes the client makes up when it starts (not 0,0). The same name
  and bytes on a new link take the seat over from the old link.
- 20 the chat's columns, 12 to 80
- 21 how many rows of earlier chat it wants
- 22 capabilities: 1 `CAP_UPPER`, capitals only; 2 `CAP_FEW`, no letters but A-Z,
  0-9 and `. : ? + - * / = $`: the server folds the rest before it breaks the rows
- 23 platform id, for the logs

A name in use gets a number (`ANN2`). Someone whose link dropped gets their seat
and score back by name while the game lasts. A full room (10) seats nobody: the
client watches, its seat 255.

### Actions

- `ACT_SAY` 1: turn, text (up to 65 letters). `turn` is `O_TURN` as it was when
  the **first letter was typed**. The server decides what the line is:
  - `/` in front: a command (`/start`, `/help`; the host's `/write` `/vote`
    `/talk` `/goal` `/bots`, each with a number)
  - typed while writing: your answer; with `.` in front, chat
  - typed while voting: a bare number is your vote, anything else chat
  - else chat. An answer or a vote that comes after its phase has ended is
    refused, to you alone: it never gets out as chat.
  - nothing at all, while voting: the entries again, to you alone.
- `ACT_START` 2: begin a game (as `/start`).
- `ACT_LIST` 3: the entries again, to you alone.
- `ACT_LEAVE` 4: get up, and go on watching.
- `ACT_SCORE` 5: everyone's score, to you alone (as `/scores`).

## Server to client

- `Q` patch: runs of offset16, length, bytes into the client's copy of the STATE
  being made
- `M` commit: seq (0 none). That copy is now the STATE.
- `T` room: index, count, then id 8, name 12, people, seats, phase, round
- `E` error: 1 no such room, 2 version, 3 columns out of range
- `L` a row of chat: number16, style, seat, lead, text

### Rows

The first `lead` letters are a name (in its seat's color) or an entry's number.
Rows a line was broken into are set in by a space or two, and have a lead of 0.

Style: 0 chat, 1 the game speaking, 2 the game speaking to you alone, 3 new
letters, 4 an entry, 5 a win, 6 an entry with its votes and author.

A row asked for with `G` has bit 6 of the style set (`LINE_AGAIN`): it is not the
next row, and says nothing of the count.

Rows are numbered from 0. Bit 7 of the style (`LINE_RESTART`) marks the first row
after a HELLO or an `R`. A client:

- having sent `H` or `R`, ignores rows until one with bit 7;
- skips a row numbered below the next it expects (it has it);
- a row numbered above: with bit 7, takes it (the rest is gone); else sends `R`.

### STATE

- 0 phase: 0 waiting, 1 writing, 2 voting, 3 results, 4 game over
- 1 turn (changes with every phase); 2 your seat; 3 the host's
- 4 round; 5 seconds left (0: no clock); 6 points to win
- 7 how many letters; 8-14 the letters
- 15 answers in; 16 entries to vote on
- 17 writing: 1 when your answer is in; voting: the number of your own entry
- 18 your vote; 19 votes in; 20 the winner's seat (255 none)
- 21 on: ten seats of 10 bytes: name 8, flags (1 used, 2 here, 4 bot, 8 has
  answered or voted), score

## What a client does by itself

- Lights the letters up as the words typed answer them.
- Keeps the chat it has room for, and scrolls back through it.
- 20 columns or fewer: when voting starts, the chat stays at entry 1 and moves by
  hand until the player has voted; then it follows the talk again.
- Sounds, from changes of the phase and the last ten seconds of a clock.
