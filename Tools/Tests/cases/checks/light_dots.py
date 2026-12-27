# light_dots.py <work> <reference recording> <recording> <first frame> <last frame> <max. pixels>
# The pixels more than 25 levels lighter than in the reference, the mean over the frames (dots along an edge where a light and a dark surface meet). The lowest 28 % of the picture (the weapon,
# the texts) stays out
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, name, first, last, limit = *sys.argv[1:4], int(sys.argv[4]), int(sys.argv[5]), float(sys.argv[6])


def frames(folder):
    return sorted(glob.glob(f"{work}/{folder}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def light(path):
    a = np.asarray(Image.open(path).convert("RGB")).astype(np.float32).mean(2)
    return a[: int(a.shape[0] * 0.72)]


a, b = frames(ref), frames(name)
if len(a) <= last or len(b) <= last:
    sys.exit(f"FAIL frames: {len(a)} / {len(b)}")
dots = float(np.mean([(light(b[i]) - light(a[i]) > 25).sum() for i in range(first, last + 1, 2)]))
print(f"{'OK' if dots <= limit else 'FAIL'} {name}: {dots:.1f} light dots a frame (<= {limit:g})")
sys.exit(0 if dots <= limit else 1)
