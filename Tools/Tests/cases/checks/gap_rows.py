# gap_rows.py <work> <reference.png> <picture.png> <x0,y0,x1,y1> <max. unevenness>
# The narrow vertical gaps between blue cubes in a part of the picture (its corners as shares of the width and the height, from the top): how much more the brightness jumps from row to row along
# a gap than in the reference (SSAA). A gap that keeps its colour in some rows only is a dotted line; its mean depth (viewport_gap_dip) does not show that
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
x0, y0, x1, y1 = (float(v) for v in sys.argv[4].split(","))
limit = float(sys.argv[5])


def part(file):
    a = np.asarray(Image.open(f"{work}/{file}").convert("RGB")).astype(np.float64)
    h, w, _ = a.shape
    return a[round(y0 * h) : round(y1 * h), round(x0 * w) : round(x1 * w)]


r, a = part(ref), part(name)
weights = [0.2126, 0.7152, 0.0722]
blue = r[..., 2] - np.maximum(r[..., 0], r[..., 1]) > 40
r, a = r @ weights, a @ weights
# A gap's pixel: blue two pixels away on both sides, and the brightness differs from there by 5 levels or more
beside = np.zeros_like(blue)
beside[:, 2:-2] = blue[:, :-4] & blue[:, 4:]
mean = np.zeros_like(r)
mean[:, 2:-2] = (r[:, :-4] + r[:, 4:]) / 2
gap = beside & (np.abs(r - mean) > 5)
jumps = lambda p: np.abs(p[:-2] - 2 * p[1:-1] + p[2:])
runs = gap[:-2] & gap[1:-1] & gap[2:]
if runs.sum() < 60:
    sys.exit(f"FAIL {name}: only {runs.sum()} places in gaps found")
own, true = jumps(a)[runs], jumps(r)[runs]
uneven = np.sqrt((np.maximum(own - true, 0) ** 2).mean())
print(f"{'OK' if uneven <= limit else 'FAIL'} {name}: rows along the gaps jump {uneven:.2f} levels more than the reference's (<= {limit}; {runs.sum()} places)")
sys.exit(0 if uneven <= limit else 1)
