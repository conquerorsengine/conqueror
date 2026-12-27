#!/usr/bin/env python3
"""strip_light.py <work> <reference folder> <picture folder> x0 x1 y0 y1 least most: the light (linear) of a bright strip and its glow, one pixel high and slanted, against the reference's.
In every column the rows within +-3 of the reference's brightest one, over what lies around them, frames 10 to 58; the sum over all columns and frames. The strip has to be bright in the reference,
else the check fails (the picture shows something else)."""
import glob
import sys

import numpy as np
from PIL import Image

work, ref, pic = sys.argv[1:4]
x0, x1, y0, y1 = map(int, sys.argv[4:8])
least, most = map(float, sys.argv[8:10])


def light(path):
    a = np.asarray(Image.open(path).convert("RGB").crop((x0, y0 - 5, x1, y1 + 5))).astype(np.float64) / 255.0
    a = np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)
    return a @ np.array([0.2126, 0.7152, 0.0722])


def files(name):
    return sorted(glob.glob(f"{work}/{name}/Recording_*/*.png"))[10:59]


def strip(p, peaks):
    total = 0.0
    for x, y in enumerate(peaks):
        q = p[y - 5:y + 6, x]
        around = np.where(np.arange(-5, 6) < 0, np.median(q[:3]), np.median(q[-3:]))
        total += (q - around)[2:9].sum()
    return total


R, T = files(ref), files(pic)
if len(R) < 40 or len(R) != len(T):
    sys.exit(f"FAIL: {len(R)} and {len(T)} pictures")
want = got = 0.0
for r, t in zip(R, T):
    a, b = light(r), light(t)
    peaks = 5 + a[5:-5].argmax(0)
    want += strip(a, peaks)
    got += strip(b, peaks)
mean = want / (len(R) * (x1 - x0))
ratio = got / max(want, 1e-9)
ok = mean > 0.05 and least <= ratio <= most
print(f"{'PASS' if ok else 'FAIL'}: the strip has {ratio:.3f} of the reference's light (allowed {least} to {most}; the reference's {mean:.3f} a column)")
sys.exit(0 if ok else 1)
