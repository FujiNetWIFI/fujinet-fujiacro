#!/usr/bin/env python3
"""torn.py OUTDIR -- the bursts of a run (a screenshot of every frame): from one
frame to the next the five lines of the chat stay, or move as one. A row twice,
half a row, or some lines moved and others not is a frame drawn from a list of
rows that was changing. Exit 1 if there is one."""
import glob
import re
import sys

from PIL import Image

CHAT = range(1, 6)


def moved(old, new):
    """By how many lines new is old, moved (None: by none)."""
    for step in (0, 1, -1, 2, -2, 3, -3, 4, -4):
        if all(new[row] == old[row + step] for row in CHAT if row + step in CHAT):
            return step
    return None


bursts = {}
for name in sorted(glob.glob(sys.argv[1] + "/*_[0-9][0-9][0-9].png")):
    bursts.setdefault(re.sub(r"_\d+\.png$", "", name), []).append(name)
bad = total = moves = 0
for burst, names in sorted(bursts.items()):
    old = None
    for num, name in enumerate(names):
        image = Image.open(name).convert("RGB")
        new = [image.crop((0, 8 + 32 * row, image.width, min(image.height, 40 + 32 * row))).tobytes() for row in range(7)]
        if old:
            total += 1
            step = moved(old, new)
            moves += bool(step)
            if step is None:
                bad += 1
                print("%s frame %d" % (burst.split("/")[-1], num))
        old = new
print("%d frames, the chat moved in %d, %d torn" % (total, moves, bad))
sys.exit(1 if bad or not moves else 0)
