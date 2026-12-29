#!/usr/bin/env python3
"""text.py OUTDIR -- each NAME.mem the rig saved (32x24 letters and
colors) as text in NAME.txt, reversed or colored grounds in [brackets]."""
import glob
import sys

for fn in sorted(glob.glob(sys.argv[1] + "/*.mem")):
    m = open(fn, "rb").read()
    with open(fn[:-4] + ".txt", "w") as f:
        for r in range(24):
            out, inv = "", False
            for x in range(32):
                c, a = m[(r * 32 + x) * 2], m[(r * 32 + x) * 2 + 1]
                if (a & 15 not in (0, 1)) != inv:
                    inv = not inv
                    out += "[" if inv else "]"
                out += chr(c) if 32 <= c < 127 else "?"
            f.write("|" + out + ("]" if inv else "") + "|\n")
