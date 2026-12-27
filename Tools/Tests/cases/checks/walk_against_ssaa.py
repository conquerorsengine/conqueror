# walk_against_ssaa.py <work> <reference recording> <recording> <first frame> <last frame> <max. mean error> <max. shift> [<min. contrast of the lines> [<least> <most sharpness>]]
# The same path frame by frame: the mean difference (levels), the common sideways / up-down shift against the reference (output pixels, least squares over the picture's
# gradient) and the contrast of thin dark lines (a pixel at least 12 levels darker than the ones two to both sides in the reference; 1 = as deep as there). The lowest 28 % of the picture
# (the weapon, the texts) stays out. Sharpness: the picture's mean second difference against the reference's
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
first, last = int(sys.argv[4]), int(sys.argv[5])
max_error, max_shift = float(sys.argv[6]), float(sys.argv[7])
min_lines = float(sys.argv[8]) if len(sys.argv) > 8 else 0.0
least, most = (float(sys.argv[9]), float(sys.argv[10])) if len(sys.argv) > 10 else (0.0, 99.0)


def frames(folder):
    return sorted(glob.glob(f"{work}/{folder}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def light(path):
    a = np.asarray(Image.open(path).convert("RGB")).astype(np.float32) @ np.array([0.25, 0.5, 0.25], np.float32)
    return a[: int(a.shape[0] * 0.72)]


def detail(p):
    return np.abs(4 * p[1:-1, 1:-1] - p[:-2, 1:-1] - p[2:, 1:-1] - p[1:-1, :-2] - p[1:-1, 2:]).mean()


a, b = frames(ref), frames(name)
if len(a) <= last or len(b) <= last:
    sys.exit(f"FAIL frames: {len(a)} / {len(b)}")
error, shift, sharp, depth, depth_ref = [], [], [], 0.0, 0.0
for i in range(first, last + 1, 3):
    s, x = light(a[i]), light(b[i])
    gx, gy = (np.roll(s, -1, 1) - np.roll(s, 1, 1)) / 2, (np.roll(s, -1, 0) - np.roll(s, 1, 0)) / 2
    inside = np.zeros_like(s, bool)
    inside[4:-4, 4:-4] = True
    edges = inside & (np.hypot(gx, gy) > 20)
    c, *_ = np.linalg.lstsq(np.stack([gx[edges], gy[edges]], 1), (x - s)[edges], rcond=None)
    shift.append(-c)
    error.append(np.abs(x - s)[inside].mean())
    sharp.append(detail(x) / detail(s))
    for axis in (0, 1):
        beside = lambda p: np.minimum(np.roll(p, 2, axis), np.roll(p, -2, axis))
        line = inside & (beside(s) - s > 12) & (s <= np.roll(s, 1, axis)) & (s <= np.roll(s, -1, axis))
        depth += (beside(x) - x)[line].sum()
        depth_ref += (beside(s) - s)[line].sum()
sx, sy = np.mean(shift, 0)
lines = depth / max(depth_ref, 1e-6)
sharpness = np.mean(sharp)
ok = least <= sharpness <= most and np.mean(error) <= max_error and max(abs(sx), abs(sy)) <= max_shift and lines >= min_lines
print(f"{'OK' if ok else 'FAIL'} {name}: error {np.mean(error):.3f} levels (<= {max_error}), shift {sx:+.3f} / {sy:+.3f} px (<= {max_shift}), lines {lines:.3f} (>= {min_lines}), sharpness {sharpness:.3f}" + (f" ({least}-{most})" if most < 99.0 else ""))
sys.exit(0 if ok else 1)
