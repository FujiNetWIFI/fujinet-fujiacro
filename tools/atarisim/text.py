#!/usr/bin/env python3
"""text.py NAME.mem ... -- the text screen in an asim memory dump, as text
(reversed letters in [brackets])."""
import sys
for fn in sys.argv[1:]:
    m = open(fn, "rb").read()[0xB550:0xB550 + 960]
    print("==", fn)
    for r in range(24):
        out, inv = "", False
        for c in m[r * 40:r * 40 + 40]:
            if (c >= 128) != inv:
                out += "[" if c >= 128 else "]"
                inv = c >= 128
            c &= 127
            out += chr(c + 32 if c < 64 else c - 64 if c < 96 else c)
        print("|%s%s|" % (out, "]" if inv else ""))
