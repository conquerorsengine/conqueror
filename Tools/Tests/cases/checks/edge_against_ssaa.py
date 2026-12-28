# edge_against_ssaa.py <work> <reference.png> <picture.png> <x0,y0,x1,y1> <max. deviation> <max. mean error>
# The edge that crosses a part of the picture (its corners as shares of the width and the height, from the top) from left to right, against a picture with 16 samples a pixel. In every column the
# subpixel place of the largest vertical step of the brightness, as `viewport_region ... edgeres` finds it, less the straight line through all of them: how far the picture's places are from the
# reference's (pixels, root mean square), and the mean difference of the four pixels around the edge (levels). A straight edge between two textures is not straight by that measure: the reference
# itself has 0.14 on the ramp, and a picture with less has a softer edge, not a better one
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
x0, y0, x1, y1 = (float(v) for v in sys.argv[4].split(","))
max_off, max_error = float(sys.argv[5]), float(sys.argv[6])


def part(file):
    a = np.asarray(Image.open(f"{work}/{file}").convert("RGB")).astype(np.float64) @ [0.2126, 0.7152, 0.0722]
    h, w = a.shape
    return a[round(y0 * h) : round(y1 * h), round(x0 * w) : round(x1 * w)]


def line(x, y):
    k = ((x - x.mean()) * (y - y.mean())).sum() / ((x - x.mean()) ** 2).sum()
    return k, y.mean() - k * x.mean()


def places(a):
    step = np.abs(np.diff(a, axis=0))
    row, x = step.argmax(0), np.arange(a.shape[1])
    ok = (row >= 1) & (row + 2 < a.shape[0]) & (step[row, x] >= 4)
    row, x = row[ok], x[ok]
    s, above, below = step[row, x], step[row - 1, x], step[row + 1, x]
    bend = above - 2 * s + below
    y = row + 0.5 + np.clip(0.5 * (above - below) / np.where(np.abs(bend) > 1e-6, bend, 1e9), -0.5, 0.5)
    k, b = line(x, y)
    near = np.abs(y - k * x - b) < 2
    x, y = x[near], y[near]
    k, b = line(x, y)
    return dict(zip(x, y - k * x - b)), k, b


r, a = part(ref), part(name)
true, k, b = places(r)
own, _, _ = places(a)
both = [x for x in true if x in own]
if len(both) < 0.8 * r.shape[1]:
    sys.exit(f"FAIL {name}: the edge is in {len(both)} of {r.shape[1]} columns only")
off = np.array([own[x] - true[x] for x in both])
off = np.sqrt(((off - off.mean()) ** 2).mean())
row = np.floor(k * np.arange(r.shape[1]) + b).astype(int)
error = np.mean([np.abs(a[y - 1 : y + 3, x] - r[y - 1 : y + 3, x]).mean() for x, y in enumerate(row) if 1 <= y < r.shape[0] - 3])
straight = lambda p: np.sqrt(np.mean(np.square(list(p.values()))))
ok = off <= max_off and error <= max_error
print(f"{'OK' if ok else 'FAIL'} {name}: the edge {off:.3f} pixels off the reference's (<= {max_off}), error {error:.2f} levels (<= {max_error}); off a straight line {straight(own):.3f}, the reference {straight(true):.3f}")
sys.exit(0 if ok else 1)
