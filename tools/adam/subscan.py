#!/usr/bin/env python3
"""Looks in zsdcc's output for its lost compare: `if (a != b) b = a;` may
compile to a subtraction whose difference is then stored for a.

    tools/adam/subscan.py FILE.asm...       (zcc -a); exit 1 if any
"""
import re
import sys

bad = 0
for f in sys.argv[1:]:
    L = [l.split(";")[0].strip().replace("\t", " ") for l in open(f)]
    label = {l[:-1]: i for i, l in enumerate(L) if l.endswith(":")}

    def used(i, depth=0):
        """the line where A, a difference, is taken for a value; None if it is loaded first"""
        for _ in range(12):
            if i >= len(L):
                return None
            l = L[i]
            m = re.match(r"j[pr] (?:(\w+), ?)?(\w+)$", l)
            if m and depth < 3:
                if m.group(1) and m.group(1).upper() in ("NZ", "C", "NC"):
                    r = used(label[m.group(2)] + 1, depth + 1) if m.group(2) in label else None
                    if r:
                        return r
                elif not m.group(1):
                    return used(label[m.group(2)] + 1, depth + 1) if m.group(2) in label else None
            elif re.match(r"ld a ?,|xor a|cp a ?, ?a$|call|ret|pop af|sbc a ?, ?a", l):
                return None
            elif re.match(r"ld [^,]+, ?a$|push af|(add|sub|and|or|xor|cp|adc|sbc)\b(?! hl| iy| ix)|(inc|dec|rlca|rrca|rla|rra)( a)?$", l):
                return i + 1
            i += 1
        return None

    for i, l in enumerate(L):
        if re.match(r"sub a, ?", l) and re.match(r"j[pr] N?Z", L[i + 1]):
            m = re.match(r"j[pr] (N?Z), ?(\w+)", L[i + 1])
            at = used(i + 2) if m.group(1) == "Z" else (label.get(m.group(2)) and used(label[m.group(2)] + 1))
            if at:
                bad += 1
                print("%s:%d: %s ... %d: %s" % (f, i + 1, l, at, L[at - 1]))
print("%d places" % bad)
sys.exit(bad > 0)
