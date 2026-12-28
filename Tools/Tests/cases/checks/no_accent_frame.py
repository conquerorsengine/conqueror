#!/usr/bin/env python3
"""no_accent_frame.py <picture prefix> <x0> <y0> <x1> <y1>: no picture of the sequence <prefix>N.png has a blue line (ImGui's keyboard navigation frame, at
least 60 pixels in a row) in the region (pixels)."""
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import picture

prefix = sys.argv[1]
x0, y0, x1, y1 = map(int, sys.argv[2:6])
files = sorted((f for f in glob.glob(prefix + "*.png") if re.fullmatch(r"\d+", f[len(prefix):-4])), key=lambda f: int(f[len(prefix):-4]))
if len(files) < 10:
    sys.exit("%d pictures" % len(files))
bad, opened = [], 0
first = None
for f in files:
    w, h, rows = picture.read(f)
    part = [r[x0 * 3:x1 * 3] for r in rows[y0:y1]]
    first = first or part
    opened += part != first
    longest = 0
    for r in part:
        run = 0
        for x in range(0, len(r), 3):
            run = run + 1 if r[x + 2] > 150 and r[x + 2] - r[x] > 80 else 0
            longest = max(longest, run)
    if longest >= 60:
        bad.append((int(f[len(prefix):-4]), longest))
print("%d pictures, the menu is in %d of them; with a blue line: %s" % (len(files), opened, bad or "none"))
sys.exit(1 if bad or opened < 5 else 0)
