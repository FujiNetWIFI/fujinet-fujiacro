#!/usr/bin/env python3
"""text.py OUTDIR -- each NAME.mem the rig saved (80x25 letters and
attributes) as text in NAME.txt, reversed or colored grounds in [brackets]."""
import glob
import sys

for fn in sorted(glob.glob(sys.argv[1] + "/*.mem")):
    m = open(fn, "rb").read()
    with open(fn[:-4] + ".txt", "w") as f:
        for r in range(25):
            out, inv = "", False
            for x in range(80):
                c, a = m[(r * 80 + x) * 2], m[(r * 80 + x) * 2 + 1]
                if (a & 0x70 != 0) != inv:
                    inv = not inv
                    out += "[" if inv else "]"
                out += "|" if c == 0xB3 else chr(c) if 32 <= c < 127 else "?"
            f.write("|" + out + ("]" if inv else "") + "|\n")
