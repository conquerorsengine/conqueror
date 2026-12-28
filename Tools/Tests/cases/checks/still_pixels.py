#!/usr/bin/env python3
# still_pixels.py <work> <recording> <levels> <most pixels>: how many pixels of a still picture range over more than so many levels within the recording. Not counted: the lowest 28 % of the
# picture (the weapon, the texts) and what moves by itself (a pixel whose surroundings, 9x9, range on average over more than the limit)
import glob
import re
import sys

import numpy as np
from PIL import Image

work, name, levels, most = sys.argv[1], sys.argv[2], float(sys.argv[3]), int(sys.argv[4])
files = sorted(glob.glob(f"{work}/{name}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])
if len(files) < 30:
    sys.exit(f"FAIL only {len(files)} frames in {name}")
low = high = None
for path in files:
    a = np.asarray(Image.open(path).convert("RGB")).astype(np.float32).mean(2)
    a = a[: int(a.shape[0] * 0.72)]
    low = a if low is None else np.minimum(low, a)
    high = a if high is None else np.maximum(high, a)
span = high - low
padded = np.pad(np.pad(span, 4, mode="edge"), ((1, 0), (1, 0))).cumsum(0).cumsum(1)
around = (padded[9:, 9:] - padded[:-9, 9:] - padded[9:, :-9] + padded[:-9, :-9]) / 81.0
count = int(((span > levels) & (around <= levels)).sum())
print(f"{name}: {count} pixels range over more than {levels:g} levels (at most {most}), beside what moves; {int((span > levels).sum())} with it")
sys.exit(0 if count <= most else 1)
