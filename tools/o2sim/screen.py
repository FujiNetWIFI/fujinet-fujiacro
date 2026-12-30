#!/usr/bin/env python3
"""screen.py -- the CHECK lines of a scenario: what the console shows, from
its memory and the video chip's registers, held to the screen the server's own
model makes of what it was sent (acrotap -cols 16).

    screen.py SIMLOG LISTING [-v]

A CHECK is some looks at the same place; one that agrees is enough (the frame
a row comes in, the tap is ahead). Exit 1 if a CHECK never does.
"""
import re
import sys

ROM = "0123456789:$ ?LP+WERTUIOQSDFGHJKAZXCVBM.-*/=YN"
LIKE = {",": ".", ";": ":", "_": "-", "|": "I", "!": ".", "'": ".", '"': ":", "&": "+", ">": ":"}
RED, GREEN, YELLOW, BLUE, VIOLET, CYAN, WHITE = range(1, 8)
SEAT = [CYAN, VIOLET, YELLOW, GREEN, RED]
# the roles of internal/screen, in order
ROLES = "text head letter lit clock late score me name system note deal number entry win result input hint".split()
COLOR = dict(text=WHITE, head=WHITE, letter=YELLOW, lit=GREEN, clock=WHITE, late=RED, system=CYAN, note=GREEN, deal=YELLOW,
             number=WHITE, entry=YELLOW, win=WHITE, result=WHITE, input=WHITE, hint=BLUE)
SLOTS, MOREX, FL_PARK = 0x23, 0x30, 1
PH_WAIT, PH_OVER = 0, 4


def symbols(path):
    table = {}
    for name, val in re.findall(r"\b([A-Za-z_][A-Za-z_0-9]*)\s*:\s+([0-9A-F]+) [A-Z-] ", open(path, errors="ignore").read()):
        table.setdefault(name, int(val, 16))
    return table


def cart_row(fixed, slot):
    at = 0x100 * (1 + slot // 10) + 18 * (slot % 10)
    row = fixed[at:at + 18]
    text = "".join(ROM[val // 4] if val % 4 == 0 and val // 4 < len(ROM) else "~" for val in row[:16])
    first, second = row[16] >> 1 & 7, row[16] >> 5
    return text, [first if col // 2 < row[17] else second for col in range(16)]


def console(xram, fixed, iram, regs):
    """The seven lines: letters and colours."""
    rows = [cart_row(fixed, slot) for slot in iram[SLOTS:SLOTS + 7]]
    text, color = list(rows[0][0]), list(rows[0][1])
    for num in range(12):
        ypos, xpos, ptr, ctl = regs[0x10 + 4 * num:0x14 + 4 * num]
        glyph = ((ptr | (ctl & 1) << 8) + ypos // 2 & 0x1FF) // 8
        col = (xpos - 16) // 8
        if glyph != 12:
            text[col], color[col] = ROM[glyph] if glyph < len(ROM) else "~", ctl >> 1 & 7
    rows[0] = "".join(text), color
    return rows


def fold(text):
    text = "".join(LIKE.get(char, char) for char in text.upper())
    return "".join(char if char in ROM else " " for char in text)


def compare(rows, model, xram, more):
    wrong = []
    for num, (line, (text, color)) in enumerate(zip(model, rows)):
        want, roles = line.split("\t")
        roles = [(ROLES[ord(roles[2 * col]) - 65], int(roles[2 * col + 1])) for col in range(16)]
        want = fold(want)
        if num == 5 and roles[15][0] == "me":           # more below: our arrow, a line lower
            want = want[:15] + text[15]
            if more == 0xF8:
                wrong.append("no arrow")
        elif num == 5 and more != 0xF8:
            wrong.append("an arrow")
        if num == 6 and xram["TLEN"]:                   # (the tap has nothing typed)
            continue
        if num == 6 and xram["ST_PHASE"] in (PH_WAIT, PH_OVER):
            want = ":ENTER=NEW GAME "
        if text != want:
            wrong.append("line %d: %r, not %r" % (num, text, want))
            continue
        for col in range(16):
            if text[col] == " ":
                continue
            role, seat = roles[col]
            if num == 0 and text.startswith("FUJIACRO") and col < 8:
                role = "head"
            if num == 6:
                role = "hint"
            if role in ("letter", "lit") and xram["TLEN"]:
                continue
            good = SEAT[seat % 5] if role == "name" else COLOR.get(role, WHITE)
            if num and col % 2 and roles[col - 1][0] in ("name", "number") and role not in ("name", "number"):
                continue                                # (colours go by pairs)
            if color[col] != good:
                wrong.append("line %d column %d (%s): colour %d, not %d" % (num, col, text[col], color[col], good))
                break
    return wrong


def main(log, listing, verbose=None):
    syms = symbols(listing)
    looks, order = {}, []
    for line in open(log, errors="ignore"):
        if line.startswith("CHECK "):
            field = line.split()
            looks.setdefault(field[1], []).append(field)
            if field[1] not in order:
                order.append(field[1])
    bad = 0
    for name in order:
        best = None
        for field in looks[name]:
            xmem, fixed, iram, regs = (bytes.fromhex(part) for part in field[3:7])
            tap = [bytes.fromhex(part).decode("latin1") for part in field[7].split(".")[:14]] if len(field) > 7 else []
            xram = {key: xmem[syms[key]] for key in ("ST_PHASE", "FLG", "TLEN")}
            rows = console(xmem, fixed, iram, regs)
            if len(tap) < 14:
                wrong = ["nothing tapped"]
            else:
                wrong = compare(rows, tap[7:] if xram["FLG"] & FL_PARK else tap[:7], xram, iram[MOREX])
            if best is None or len(wrong) < len(best[0]):
                best = wrong, rows, field[2]
            if not wrong:
                break
        wrong, rows, frame = best
        print("%s %s (frame %s)%s" % ("ok " if not wrong else "BAD", name, frame, "" if not wrong else ": " + "; ".join(wrong[:4])))
        bad += bool(wrong)
        if wrong or verbose:
            for text, _ in rows:
                print("    |" + text + "|")
    print("%d of %d checks good" % (len(order) - bad, len(order)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:4]))
