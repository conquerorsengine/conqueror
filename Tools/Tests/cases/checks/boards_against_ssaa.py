# boards_against_ssaa.py <work> <reference recording> <recording> <first frame> <last frame> <max. mean error> <min. depth of the dark frame>
# The FPS template's moving target boards on a walk, against the same path with SSAA: the mean difference (levels) inside the boards, and how dark their thin dark frame is against the
# wood beside it (1 = as in the reference). A board is found in the reference by its wood (red at least 45 levels above blue)
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
first, last = int(sys.argv[4]), int(sys.argv[5])
max_error, min_frame = float(sys.argv[6]), float(sys.argv[7])


def frames(folder):
    return sorted(glob.glob(f"{work}/{folder}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def grow(mask, n):
    out = mask.copy()
    for _ in range(n):
        p = np.pad(out, 1)
        out = p[1:-1, 1:-1] | p[:-2, 1:-1] | p[2:, 1:-1] | p[1:-1, :-2] | p[1:-1, 2:]
    return out


a, b = frames(ref), frames(name)
if len(a) <= last or len(b) <= last:
    sys.exit(f"FAIL frames: {len(a)} / {len(b)}")
error, pixels, dark, dark_ref = 0.0, 0, 0.0, 0.0
for i in range(first, last + 1, 2):
    s, x = (np.asarray(Image.open(p).convert("RGB")).astype(np.float32) for p in (a[i], b[i]))
    h = int(s.shape[0] * 0.72)
    s, x = s[:h], x[:h]
    wood = s[..., 0] - s[..., 2] > 45
    board = grow(wood, 3)
    ls, lx = s @ np.array([0.3, 0.6, 0.1], np.float32), x @ np.array([0.3, 0.6, 0.1], np.float32)
    # The frame: at most 60 levels bright, the wood within three pixels
    frame = grow(wood, 2) & (ls < 60)
    error += np.abs(ls - lx)[board].sum()
    pixels += int(board.sum())
    if frame.any() and wood.any():
        level = ls[wood].mean()
        dark += (level - lx[frame]).sum()
        dark_ref += (level - ls[frame]).sum()
if pixels < 2000:
    sys.exit(f"FAIL {name}: no board in the picture ({pixels} pixels)")
error /= pixels
frame = dark / max(dark_ref, 1e-6)
ok = error <= max_error and frame >= min_frame
print(f"{'OK' if ok else 'FAIL'} {name}: {pixels} board pixels, error {error:.2f} levels (<= {max_error}), dark frame {frame:.3f} (>= {min_frame})")
sys.exit(0 if ok else 1)
