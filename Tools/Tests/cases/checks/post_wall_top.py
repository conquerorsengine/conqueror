#!/usr/bin/env python3
# post_wall_top.py <reference prefix> <image prefix> <frames> <max sky below the wall top> <max wall above it> [min measured frames]
# Liste 6 item 3: the platform target's post against the far wall. Finds, in the reference (SSAA), where the post crosses the wall's top edge, and
# compares the seven columns of the post and its sides with the picture's own wall six to nine columns away, in both pictures. Mean brightness (0-255)
# that is too light in the four rows below the wall's top (sky hanging into the wall) and too dark in the four rows above it (wall standing into the sky)
import sys
import numpy as np
from PIL import Image

VIEW = (405, 150, 1438, 800)   # the Game view in the default layout at 1920 x 1080


def load(path):
    a = np.asarray(Image.open(path).convert('RGB').crop(VIEW)).astype(np.float32)
    return a @ np.array([.299, .587, .114], np.float32)


def crossing(r):
    """The column of the post and the wall's top row: sky on both sides above, dark wall on both sides below, the dark post between"""
    c = np.cumsum(np.pad(r, ((1, 0), (0, 0))), 0)
    best = (-1e9, 0, 0)
    w = r.shape[1]
    for t in range(290, 400):
        up, down = (c[t - 2] - c[t - 7]) / 5, (c[t + 7] - c[t + 2]) / 5
        left, right, post = up[2:w - 10], up[10:w - 2], np.stack([up[5:w - 7], up[6:w - 6], up[7:w - 5]])
        lw, rw, dark, x = down[2:w - 10], down[10:w - 2], post.min(0), np.arange(w - 12)
        ok = (left > 150) & (right > 150) & (lw < 115) & (rw < 115) & (lw > 50) & (rw > 50) & (dark < 110) & (abs(left - right) < 40) & (x > 380) & (x < 620)
        s = np.where(ok, np.minimum(left, right) - np.maximum(lw, rw) + (left - dark) * .5 + (r[t - 1, 2:w - 10] - r[t, 2:w - 10]), -1e9)
        k = int(np.argmax(s))
        if s[k] > best[0]:
            best = (s[k], k + 5 + int(np.argmin(post[:, k])), t)
    return best[1:] if best[0] > 0 else None


def own_edge(a, x, t):
    rows = slice(t - 4, t + 4)
    far = [x - 9, x - 8, x - 7, x + 7, x + 8, x + 9]
    return a[rows][:, x - 3:x + 4] - np.median(a[rows][:, far], 1, keepdims=True)


ref, cur, frames, max_below, max_above = sys.argv[1], sys.argv[2], int(sys.argv[3]), float(sys.argv[4]), float(sys.argv[5])
need = int(sys.argv[6]) if len(sys.argv) > 6 else 15
diffs = []
for i in range(4, frames):
    r = load(f'{ref}_{i}.png')
    at = crossing(r)
    if at:
        diffs.append(own_edge(load(f'{cur}_{i}.png'), *at) - own_edge(r, *at))
if len(diffs) < need:
    print(f'post_wall_top: the post crosses the wall top in only {len(diffs)} frames')
    sys.exit(1)
d = np.stack(diffs)
below, above = np.clip(d[:, 4:], 0, None).mean(), np.clip(-d[:, :4], 0, None).mean()
print(f'post_wall_top: {len(diffs)} frames, sky below the wall top {below:.2f} (max {max_below}), wall above it {above:.2f} (max {max_above})')
sys.exit(1 if below > max_below or above > max_above else 0)
