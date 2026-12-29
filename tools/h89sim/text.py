#!/usr/bin/env python3
"""text.py OUTDIR -- each NAME.mem h89sim.py saved (the 80x25 cells the game
means to show) as text in NAME.txt, reverse video in [brackets]; it says how
many cells of the H19's picture, NAME.ppm, are not those, drawn from the
terminal's own font ROM ($H19_FONT). Each NAME.ppm becomes a PNG."""
import glob
import os
import sys

from PIL import Image

ROM = os.environ.get("H19_FONT", os.path.expanduser("~/.local/share/fujinet-go-h89/roms/2716_444-29_h19font.u420"))
rom = open(ROM, "rb").read()
wrong = seen = 0
for name in sorted(glob.glob(sys.argv[1] + "/*.ppm")):
    img = Image.open(name)
    img.save(name[:-4] + ".png")
    os.remove(name)
    try:
        mem = open(name[:-4] + ".mem", "rb").read()
    except FileNotFoundError:
        continue
    dots = img.convert("L").load()
    seen += 1
    with open(name[:-4] + ".txt", "w") as txt:
        for row in range(25):
            out, inv = "", False
            for col in range(80):
                cell = mem[row * 80 + col]
                if (cell >= 128) != inv:
                    inv = not inv
                    out += "[" if inv else "]"
                out += chr(cell & 127) if 32 <= cell & 127 < 127 else "?"
                for line in range(10):
                    bits = 0
                    for dot in range(8):
                        bits = bits << 1 | (dots[col * 8 + dot, (row * 10 + line) * 2] > 96)
                    if bits != rom[(cell & 127) * 16 + line] ^ (255 if cell >= 128 else 0):
                        wrong += 1
                        break
            txt.write("|" + out + ("]" if inv else "") + "|\n")
print("text.py: %d screens, %d cells not what they should be" % (seen, wrong))
