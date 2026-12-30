#!/usr/bin/env python3
"""pageuse.py LISTING... -- where each 256 of a page's listing ends."""
import re
import sys

for name in sys.argv[1:]:
    last, at = {}, 0x800
    for line in open(name, errors="ignore"):
        hit = re.match(r"^(?:\(\d+\))?\s*\d+/\s*([0-9A-F]{3,4}) :(.*)", line)
        if hit:
            if hit.group(2).strip().startswith("org "):
                last[at >> 8 if at & 255 else (at >> 8) - 1] = at
            at = int(hit.group(1), 16)
    print(name.split("/")[-1], " ".join("%X" % val for key, val in sorted(last.items()) if val > 0x800))
