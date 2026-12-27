# dark_part_whole.py <work> <reference recording> <recording> <x0> <y0> <x1> <y1> <first frame> <last frame> <levels> <max. frames>
# A thin dark part (the flat foot of a target) in a region of the picture: in how many frames does it have a hole, a pixel lighter than the reference by more than <levels> where the reference is
# dark on both sides too
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
x0, y0, x1, y1, first, last = (int(v) for v in sys.argv[4:10])
levels, most = float(sys.argv[10]), int(sys.argv[11])


def frames(folder):
    return sorted(glob.glob(f"{work}/{folder}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def light(path):
    return np.asarray(Image.open(path).convert("L")).astype(np.float32)[y0:y1, x0:x1]


a, b = frames(ref), frames(name)
if len(a) <= last or len(b) <= last:
    sys.exit(f"FAIL frames: {len(a)} / {len(b)}")
holes, seen = [], 0
for i in range(first, last + 1):
    s, x = light(a[i]), light(b[i])
    dark = s < s.min() + 25
    inside = dark & np.roll(dark, 1, 1) & np.roll(dark, -1, 1)
    inside[:, [0, -1]] = False
    seen += inside.any()
    if inside.any() and (x - s)[inside].max() > levels:
        holes.append(i)
text = f"{name} against {ref}: a hole in {len(holes)} of {seen} frames {holes} (limit {most})"
sys.exit(f"FAIL {text}" if len(holes) > most or seen < (last - first) // 2 else print(f"OK {text}"))
