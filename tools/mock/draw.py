#!/usr/bin/env python3
"""draw.py -- acromock's screens as pictures, in each machine's own letters
and colours: cd server && go run ./cmd/acromock | ../tools/mock/draw.py ../docs/look
The fonts come from the ROMs on this machine and stay out of the repo."""
import gzip, json, os, sys
from PIL import Image, ImageDraw, ImageFont

H = os.path.expanduser("~")
Text, Head, Letter, Lit, Clock, Late, Score, Me, Name, System, Note, Deal, Number, Entry, Win, Result, Input, Hint = range(18)


def rd(p, a=0, n=None):
    b = open(p, "rb").read()
    return b[a:a + n] if n else b[a:]


def psf(p):
    b = gzip.open(p).read()
    if b[:2] == b"\x36\x04":
        return b[4:4 + 256 * b[3]]
    off, size = int.from_bytes(b[8:12], "little"), int.from_bytes(b[20:24], "little")
    return b[off:off + 256 * size]


pc = psf("/usr/share/kbd/consolefonts/drdos8x8.psfu.gz")
os_ = rd(H + "/Workspace/OS Roms/ATARIXL.ROM", 0x2000, 1024)
zx = rd(H + "/Workspace/zx-research/roms/spectrum/spectrum.rom", 0x3D00, 768)
gr = rd(H + "/.local/share/fujinet-go-intv/roms/grom.bin", 0, 95 * 8)
h19 = rd(H + "/.local/share/fujinet-go-h89/roms/2716_444-29_h19font.u420")
o2 = rd(H + "/.local/share/fujinet-go-o2/roms/charset_i8244.bin")
O2 = {c: i for i, c in enumerate("0123456789:$ ?LP+WERTUIOQSDFGHJKAZXCVBM.-*/=YN")}
O2SUB = {",": ".", "!": ".", "'": "", "(": "-", ")": "-", ">": ":", "_": "-", ";": ":", '"': ""}


def glyph(m, ch):
    if m == "msdos":
        return pc[ch * 8:ch * 8 + 8]
    if m == "atari":
        c = ch - 32 if ch < 96 else ch
        return os_[c * 8:c * 8 + 8]
    if m == "zx":
        return zx[(ch - 32) * 8:(ch - 32) * 8 + 8]
    if m == "intv":
        return gr[(ch - 32) * 8:(ch - 32) * 8 + 8]
    if m == "h89":
        return h19[ch * 16:ch * 16 + 10]
    return o2[O2.get(chr(ch), 12) * 8:O2.get(chr(ch), 12) * 8 + 8]


def rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


CGA = [rgb(x) for x in "000000 0000AA 00AA00 00AAAA AA0000 AA00AA AA5500 AAAAAA 555555 5555FF 55FF55 55FFFF FF5555 FF55FF FFFF55 FFFFFF".split()]
ZX = [rgb(x) for x in "000000 0000FF FF0000 FF00FF 00FF00 00FFFF FFFF00 FFFFFF".split()]
STIC = [rgb(x) for x in "000000 0045FF FF3D10 C9CFAB 386B3F 00A756 FAEA50 FFFFFF".split()]
VDC = [rgb(x) for x in "000000 C75151 56C469 C9C065 6A7BE8 C76BD0 5CC5C9 E8E8E8".split()]


def colours(m, c, row):
    r, s = c["Role"], c["Seat"]
    if m == "msdos":
        f = {Letter: 14, Lit: 10, Clock: 15, Late: 12, Head: 15, Name: [11, 13, 14, 10, 12, 9, 3, 5, 6, 2][s % 10], Me: 15, Number: 15, Entry: 14,
             System: 8, Note: 3, Deal: 14, Win: 15, Hint: 8}.get(r, 7)
        bar = row == 0 or r in (Letter, Lit, Clock, Late)
        return CGA[f if c["Ch"] != 0xB3 else 1], CGA[1 if bar else 0]
    if m == "zx":
        f = {Letter: 6, Lit: 4, Clock: 7, Late: 2, Head: 7, Name: [5, 3, 6, 4, 2][s % 5], Number: 7, Entry: 6, System: 5, Note: 4, Deal: 6, Win: 7, Hint: 5}.get(r, 7)
        return ZX[f], ZX[1 if row == 0 else 0]
    if m == "intv":
        f = {Letter: 6, Lit: 5, Clock: 7, Late: 2, Head: 7, Name: [3, 6, 5, 2, 3][s % 5], Number: 7, Entry: 6, System: 3, Note: 5, Deal: 6, Win: 7, Hint: 3}.get(r, 7)
        return STIC[f], STIC[1 if row == 0 else 0]
    if m == "o2":
        f = {Letter: 3, Lit: 2, Clock: 7, Late: 1, Name: [6, 5, 3, 2, 1][s % 5], Number: 7, Entry: 3, System: 6, Note: 2, Deal: 3, Hint: 4}.get(r, 7)
        return VDC[f], (0, 0, 0)
    if m == "h89":
        w, k = (232, 236, 240), (8, 10, 12)
        return (k, w) if (row == 0 and r != Lit) or r in (Number, Deal, Win) and c["Ch"] != 32 else (w, k)
    # Atari: a row is one hue, its letters a lighter shade; a few cells reversed
    tint = {Note: ("0E4A2A", "9FE8B0"), Deal: ("5A4000", "FFE48A"), Entry: ("103070", "B8D4FF"), Number: ("103070", "B8D4FF"),
            Win: ("5A1A5A", "FFC0FF"), Input: ("303030", "FFFFFF"), Hint: ("303030", "FFFFFF")}
    bg, fg = "000000", "D8D8D8"
    if row == 0:
        bg, fg = "1C3C98", "F0F4FF"
    elif row <= 2:
        bg, fg = "14244C", "C8D8FF"
    else:
        for x in c["roles"]:
            if x in tint:
                bg, fg = tint[x]
    f, b = rgb(fg), rgb(bg)
    return (b, f) if r in (Lit, Number, Late) else (f, b)


def draw(s):
    m, cells = s["Machine"], s["Cells"]
    ch, (sx, sy) = {"msdos": (8, (1, 2)), "h89": (10, (1, 2)), "atari": (8, (2, 2)), "zx": (8, (2, 2)), "intv": (8, (4, 4)), "o2": (32, (4, 2))}[m]
    rows, cols = len(cells), len(cells[0])
    im = Image.new("RGB", (cols * 8, rows * ch), (0, 0, 0))
    px = im.load()
    for y, row in enumerate(cells):
        roles = {c["Role"] for c in row}
        for x, c in enumerate(row):
            c["roles"] = roles
            if m == "o2":
                t = O2SUB.get(chr(c["Ch"]), chr(c["Ch"])) or " "
                c["Ch"] = ord(t)
            f, b = colours(m, c, y)
            g = glyph(m, c["Ch"])
            for j in range(ch):
                k = j
                if m == "o2":
                    k = (j - 8) // 2 if 8 <= j < 24 else -1
                bits = g[k] if 0 <= k < len(g) else 0
                for i in range(8):
                    px[x * 8 + i, y * ch + j] = f if bits >> (7 - i) & 1 else b
    im = im.resize((im.width * sx, im.height * sy), Image.NEAREST)
    pad = Image.new("RGB", (im.width + 32, im.height + 32), (0, 0, 0))
    pad.paste(im, (16, 16))
    return pad


names = {"msdos": "MS-DOS, 80x25", "h89": "Heathkit H89, 80x24", "atari": "Atari 8-bit, 40x24 (Apple II, CoCo 3 alike)",
         "zx": "ZX Spectrum, 32x24 (ADAM, CoCo 1/2 alike)", "intv": "Intellivision, 20x12", "o2": "Odyssey 2, 16x7"}
font = ImageFont.truetype(os.popen("fc-match -f '%{file}' 'DejaVu Sans'").read(), 18)
shots = json.load(sys.stdin)
for m in names:
    ims = [(s["Moment"], draw(s)) for s in shots if s["Machine"] == m]
    sheet = Image.new("RGB", (sum(i.width for _, i in ims) + 20 * (len(ims) + 1), ims[0][1].height + 60), (70, 74, 82))
    d, x = ImageDraw.Draw(sheet), 20
    for t, i in ims:
        d.text((x, 12), f"{names[m]}: {t}", font=font, fill=(240, 240, 240))
        sheet.paste(i, (x, 40))
        x += i.width + 20
    sheet.save(f"{sys.argv[1]}/{m}.png")
