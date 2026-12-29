#!/usr/bin/env python3
"""text.py OUTDIR -- each NAME.mem the rig saved, as text in NAME.txt
([reversed] letters in brackets), and for a CoCo 3, whose letters MAME has not
got (no GIME character ROM), its screen as a picture in NAME.png, drawn from
the bytes with XRoar's copy of the font and an RGB monitor's colors."""
import glob, os, sys
FONT = os.path.expanduser("~/Workspace/xroar-1.11/src/tcc1014/font-gime.png")
PAL = [0, 2, 6, 1, 9, 12, 7, 54, 63, 56, 0, 27, 54, 26, 45, 38]     # scr3.c's


def rgb(c):
    return tuple(85 * ((c >> h & 1) * 2 + (c >> l & 1)) for h, l in ((5, 2), (4, 1), (3, 0)))


def picture(m, fn):
    from PIL import Image
    font = Image.open(FONT).convert("L").load()
    im = Image.new("RGB", (320, 192))
    px = im.load()
    for i in range(960):
        c, a = m[i * 2] & 127, m[i * 2 + 1]
        f, b = rgb(PAL[8 + (a >> 3 & 7)]), rgb(PAL[a & 7])
        for y in range(8):
            for x in range(8):
                on = font[c % 16 * 8 + x, c // 16 * 8 + y] > 127 or a & 64 and y == 7
                px[i % 40 * 8 + x, i // 40 * 8 + y] = f if on else b
    im.resize((640, 384), 0).save(fn)


for fn in sorted(glob.glob(sys.argv[1] + "/*.mem")):
    m = open(fn, "rb").read()
    three = len(m) == 1920
    cols = 40 if three else 32
    with open(fn[:-4] + ".txt", "w") as f:
        for r in range(24):
            out, inv = "", False
            for x in range(cols):
                k = r * cols + x
                c, rev = (m[k * 2], m[k * 2 + 1] & 7 == 7) if three else (m[k] & 127, m[k] >= 128)
                if three and m[k * 2 + 1] & 64:
                    c = 95
                if rev != inv:
                    out += "[" if rev else "]"
                    inv = rev
                out += chr(c) if 32 <= c < 127 else "?"
            f.write("|" + out + ("]" if inv else "") + "|\n")
    if three:
        picture(m, fn[:-4] + ".png")
