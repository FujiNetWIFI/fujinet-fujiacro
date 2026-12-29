#!/usr/bin/env python3
"""text.py OUTDIR -- each NAME.mem the rig saved (what scr.c means to show,
32x24 letters and colors, then the screen's 6912 bytes) as text in NAME.txt,
colored grounds in [brackets]; it says so if the screen is not that. Each
NAME.ppm becomes a PNG."""
import glob
import os
import sys

from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "coco"))
from mkfont import font

glyphs = bytes(font())
wrong = 0
for fn in sorted(glob.glob(sys.argv[1] + "/*.mem")):
    m = open(fn, "rb").read()
    scr = m[1536:]
    with open(fn[:-4] + ".txt", "w") as f:
        for r in range(24):
            out, inv = "", False
            for x in range(32):
                c, a = m[(r * 32 + x) * 2], m[(r * 32 + x) * 2 + 1]
                if (a & 0x38 != 0) != inv:
                    inv = not inv
                    out += "[" if inv else "]"
                out += chr(c) if 32 <= c < 127 else "?"
                bits = bytes(scr[(r & 0x18) << 8 | n << 8 | (r & 7) << 5 | x] for n in range(8))
                if bits != glyphs[(c - 32) * 8:(c - 32) * 8 + 8] or scr[6144 + r * 32 + x] != a:
                    wrong += 1
            f.write("|" + out + ("]" if inv else "") + "|\n")
print("text.py: %d cells of the screen are not what they should be" % wrong)
for fn in glob.glob(sys.argv[1] + "/*.ppm"):
    im = Image.open(fn)
    im.resize((im.size[0] * 2, im.size[1] * 2) if im.size[0] < 400 else im.size, Image.NEAREST).save(fn[:-4] + ".png")
    os.remove(fn)
