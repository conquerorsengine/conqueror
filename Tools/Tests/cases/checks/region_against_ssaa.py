# region_against_ssaa.py <work> <reference recording> <recording> <first frame> <last frame> <x0,y0,x1,y1> <max. mean error> [<min. contrast of the texture>]
# A part of the picture (its corners as shares of the width and the height) frame by frame against the same frames of the reference: the mean difference (levels, the largest
# channel) and how much of the reference's fine texture is there (the regression of the high frequencies on the reference's: 1 as strong, 0 gone or another one). The contrast is the
# one of the worst frame
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
first, last = int(sys.argv[4]), int(sys.argv[5])
x0, y0, x1, y1 = (float(v) for v in sys.argv[6].split(","))
max_error = float(sys.argv[7])
min_texture = float(sys.argv[8]) if len(sys.argv) > 8 else 0.0


def frames(folder):
    return sorted(glob.glob(f"{work}/{folder}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def part(path):
    a = np.asarray(Image.open(path).convert("RGB")).astype(np.float32)
    h, w = a.shape[:2]
    return a[round(y0 * h) : round(y1 * h), round(x0 * w) : round(x1 * w)]


def fine(a):
    m = a.mean(2)
    soft = m
    for axis in (0, 1):
        soft = (soft + sum(np.roll(soft, d, axis) for d in (-2, -1, 1, 2))) / 5
    return (m - soft)[3:-3, 3:-3]


a, b = frames(ref), frames(name)
if len(a) <= last or len(b) <= last:
    sys.exit(f"FAIL frames: {len(a)} / {len(b)}")
error, texture = [], []
for i in range(first, last + 1):
    s, x = part(a[i]), part(b[i])
    error.append(np.abs(x - s).max(2).mean())
    fs, fx = fine(s), fine(x)
    texture.append(float((fs * fx).sum() / (fs * fs).sum()))
ok = np.mean(error) <= max_error and min(texture) >= min_texture
print(f"{'OK' if ok else 'FAIL'} {name}: error {np.mean(error):.3f} levels (<= {max_error}), texture at least {min(texture):.3f} (>= {min_texture}), on average {np.mean(texture):.3f}")
sys.exit(0 if ok else 1)
