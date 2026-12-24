# ssaa_distance.py <work dir> <SSAA prefix> <prefix> <most mean error> <least sharpness> <most sharpness> [x0 y0 x1 y1 of the picture, 0..1]: how far the recording
# <prefix>_0.png, _1.png ... is from the SSAA recording of the same camera path. Mean error in levels, sharpness = the mean second difference against SSAA's.
import glob, sys
import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
most, lo, hi = map(float, sys.argv[4:7])
box = [float(v) for v in sys.argv[7:11]] or [0.214, 0.18, 0.745, 0.74]


def load(path):
    with Image.open(path) as im:
        a = np.asarray(im.convert("RGB")).astype(np.float32)
    h, w = a.shape[:2]
    return a[int(box[1] * h):int(box[3] * h), int(box[0] * w):int(box[2] * w)]


def detail(a):
    g = a.mean(2)
    return np.abs(4 * g[1:-1, 1:-1] - g[:-2, 1:-1] - g[2:, 1:-1] - g[1:-1, :-2] - g[1:-1, 2:]).mean()


count = len(glob.glob(f"{work}/{name}_[0-9]*.png"))
if count == 0 or count != len(glob.glob(f"{work}/{ref}_[0-9]*.png")):
    sys.exit(f"{name}: {count} pictures, {ref} has another number")
error, sharp = [], []
for i in range(count):
    a, s = load(f"{work}/{name}_{i}.png"), load(f"{work}/{ref}_{i}.png")
    if a.shape != s.shape:
        sys.exit(f"{name}: picture {i} has another size")
    error.append(np.abs(a - s).mean())
    sharp.append(detail(a) / detail(s))
e, r = float(np.mean(error)), float(np.mean(sharp))
print(f"{name}: mean error against SSAA {e:.3f} levels (limit {most}), sharpness {r:.3f} (limits {lo}-{hi})")
sys.exit(0 if e <= most and lo <= r <= hi else 1)
