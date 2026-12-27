#!/usr/bin/env python3
"""thin_shadow_steady.py <work> <reference folder> <picture folder> x0 x1 y0 y1 missing step error: a thin shadow on light ground, frame by frame against the reference's (SSAA). Its strength is the
sum of the pixels' blue (b - r) over the ground's; in how many frames less than half of the reference's is there, how much the strength changes from frame to frame (1: the whole shadow), the mean
error of its pixels (and their neighbours above and below) in levels. Fails too when the reference shows it in fewer than ten frames."""
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, pic = sys.argv[1:4]
x0, x1, y0, y1 = map(int, sys.argv[4:8])
missing, step, most = map(float, sys.argv[8:11])


def files(name):
    return sorted(glob.glob(f"{work}/{name}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def blue(path):
    a = np.asarray(Image.open(path).convert("RGB").crop((x0, y0, x1, y1))).astype(np.float64)
    return a[..., 2] - a[..., 0]


R, T = files(ref), files(pic)
if len(R) < 60 or len(T) < 60:
    sys.exit(f"FAIL: {len(R)} and {len(T)} pictures")
# The place is given for a game view of 1094 x 588 (Linux); it is as many pixels as its window leaves it (1098 x 604 on Windows), its height holds the same angle
w, h = Image.open(R[0]).size
x0, x1 = (round(w / 2 + (x - 547) * h / 588) for x in (x0, x1))
y0, y1 = (round(h / 2 + (y - 294) * h / 588) for y in (y0, y1))
strength, error = [], []
for r, t in zip(R[10:60], T[10:60]):
    a, b = blue(r), blue(t)
    ground = np.median(a) + 6.0
    inside = a > ground
    if (a - ground)[inside].sum() < 40.0:
        continue
    near = inside.copy()
    near[1:] |= inside[:-1]
    near[:-1] |= inside[1:]
    strength.append(np.clip(b - ground, 0, None)[near].sum() / np.clip(a - ground, 0, None)[near].sum())
    error.append(np.abs(b - a)[near].mean())
if len(strength) < 10:
    sys.exit(f"FAIL: the reference shows the shadow in {len(strength)} frames only")
s = np.array(strength)
gone, change, wrong = int((s < 0.5).sum()), float(np.abs(np.diff(s)).mean()), float(np.mean(error))
ok = gone <= missing and change <= step and wrong <= most
print(f"{'PASS' if ok else 'FAIL'}: missing in {gone} of {len(s)} frames (allowed {missing:.0f}), changes by {change:.2f} a frame ({step}), error {wrong:.1f} levels ({most})")
sys.exit(0 if ok else 1)
