#!/usr/bin/env python3
"""old_colour_gone.py <work> <recording>...: a blue picture on the cubes of the pyramid was replaced by an orange one during each recording. From the first frame that shows the orange faces on, no
pixel in and around the pyramid may still be blue. Prints the most blue pixels of a frame and for how many frames there are any."""
import glob
import re
import sys

import numpy as np
from PIL import Image

work, names = sys.argv[1], sys.argv[2:]
bad = False
for name in names:
    files = sorted(glob.glob(f"{work}/{name}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])
    blue, orange = [], []
    for f in files:
        a = np.asarray(Image.open(f).convert("RGB")).astype(np.int32)
        h, w = a.shape[:2]
        a = a[: int(h * 0.75), int(w * 0.25) : int(w * 0.75)]   # (without the weapon and the ammunition display)
        blue.append(int(((a[..., 2] - a[..., 0] > 60) & (a[..., 2] - a[..., 1] > 40)).sum()))
        orange.append(int(((a[..., 0] - a[..., 2] > 80) & (a[..., 0] - a[..., 1] > 40)).sum()))
    if len(files) < 60 or blue[0] < 2000 or orange[-1] < 2000:
        print(f"FAIL {name}: {len(files)} pictures, blue at first {blue[:1]}, orange at last {orange[-1:]}")
        bad = True
        continue
    first = next(i for i, o in enumerate(orange) if o > 0.5 * orange[-1])
    late = blue[first:]
    frames = sum(1 for b in late if b > 0)
    ok = max(late) == 0 and len(late) > 20
    bad |= not ok
    print(f"{'OK' if ok else 'FAIL'} {name}: orange from picture {first} of {len(files)} on, then at most {max(late)} blue pixels, in {frames} pictures ({late[:12]})")
sys.exit(1 if bad else 0)
