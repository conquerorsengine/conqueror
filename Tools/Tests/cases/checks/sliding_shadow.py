#!/usr/bin/env python3
"""sliding_shadow.py <work> <reference folder> <picture folder> x0 x1 y0 y1 strength least trail: the shadow of a far sliding target on the light ground while the camera stands, against the reference's
(SSAA). Shadow pixels: darker than the ground (the pixel's bright times) in the reference's frame. strength: at least this share of the reference's darkness on average, least: in the worst frame,
trail: at most this share of it where the reference has no shadow in that frame but in another one. Fails too when the reference shows hardly any shadow."""
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, pic = sys.argv[1:4]
x0, x1, y0, y1 = map(int, sys.argv[4:8])
strength, least, trail = map(float, sys.argv[8:11])


def load(name):
    files = sorted(glob.glob(f"{work}/{name}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])[-120:]
    if len(files) < 120:
        sys.exit(f"FAIL: {len(files)} pictures in {name}")
    # The place is given for a game view of 1062 x 558; the picture's height holds the same angle in another one
    w, h = Image.open(files[0]).size
    box = [round(w / 2 + (x0 - 531) * h / 558), round(h / 2 + (y0 - 279) * h / 558), round(w / 2 + (x1 - 531) * h / 558), round(h / 2 + (y1 - 279) * h / 558)]
    return np.stack([np.asarray(Image.open(f).convert("RGB").crop(box), dtype=np.float32).mean(2) for f in files])


def dark(a):
    return np.clip(np.percentile(a, 90, axis=0) - a - 2.0, 0.0, None)


R, T = dark(load(ref)), dark(load(pic))
inside = R > 4.0
reach = inside.any(0)
whole = R.sum((1, 2))
if reach.sum() < 60 or whole.min() < 100.0:
    sys.exit(f"FAIL: the reference shows a shadow in {int(reach.sum())} pixels only")
s = (T * inside).sum((1, 2)) / whole
t = float(((T * ~inside * reach).sum((1, 2)) / whole).mean())
ok = s.mean() >= strength and s.min() >= least and t <= trail
print(f"{'PASS' if ok else 'FAIL'}: {s.mean():.2f} of the reference's darkness (at least {strength}), {s.min():.2f} in the worst frame ({least}), trail {t:.2f} ({trail})")
sys.exit(0 if ok else 1)
