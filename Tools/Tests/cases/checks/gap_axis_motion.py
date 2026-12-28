#!/usr/bin/env python3
"""gap_axis_motion.py <prefix>: pictures <prefix>_0.png ... of the Viewport while the camera flies 20 m away from the pyramid and back without a pause (half a metre a frame). Follows 48 points in
the three gaps of its lowest row from the camera's place; a colour that comes and goes is far from the mean of the frame before and the frame after it. At most 3 % of the points may do so by more
than 8 levels; the red line must be there."""
import sys

import numpy as np
from PIL import Image

W, H, X0, Y0 = 1060, 557, 429, 185   # the Viewport's picture in the window
focal = (H / 2) / np.tan(np.radians(22.5))
pitch, yaw = -np.radians(18.681), -np.radians(1.043)
turn = np.array([[np.cos(yaw), 0, np.sin(yaw)], [0, 1, 0], [-np.sin(yaw), 0, np.cos(yaw)]]) @ np.array([[1, 0, 0], [0, np.cos(pitch), -np.sin(pitch)], [0, np.sin(pitch), np.cos(pitch)]])
forward = turn @ np.array([0, 0, -1.0])
start = np.array([-0.7889, 3.1102, 14.1798]) - forward * 10
points = np.array([[x, y, 2.5] for x in (-2.475, -1.425, -0.375) for y in np.linspace(0.13, 0.87, 16)])


def way(i):
    return 0 if i < 5 else -(i - 4) * 0.5 if i < 45 else -20 + (i - 44) * 0.5


def colour(image, x, y):
    x, y = x - 0.5, y - 0.5
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    f, g = (x - i)[:, None], (y - j)[:, None]
    return (image[j, i] * (1 - f) + image[j, i + 1] * f) * (1 - g) + (image[j + 1, i] * (1 - f) + image[j + 1, i + 1] * f) * g


rows, blue, red = [], [], []
for i in range(4, 85):
    image = np.asarray(Image.open(f"{sys.argv[1]}_{i}.png").convert("RGB").crop((X0, Y0, X0 + W, Y0 + H)), dtype=np.float32)
    v = (points - (start + forward * way(i))) @ turn
    x, y = W / 2 + focal * v[:, 0] / -v[:, 2], H / 2 - focal * v[:, 1] / -v[:, 2]
    rows.append(np.mean([colour(image, x + o, y) for o in (-1, 0, 1)], 0))
    side = colour(image, x + 5, y)
    blue.append(np.mean(side[:, 2] - side[:, 0] > 60))
    red.append(np.mean(np.max((rows[-1][:, 0] - rows[-1][:, 1] - side[:, 0] + side[:, 1]).reshape(3, 16), 1)))
if np.mean(blue) < 0.9:
    sys.exit(f"FAIL the pyramid is not where the camera should see it ({100 * np.mean(blue):.0f} % of the points beside the gaps are blue)")
rows = np.array(rows)
blink = (np.abs(rows[:-2] - 2 * rows[1:-1] + rows[2:]) / 2).max(2)
share, line = 100 * np.mean(blink > 8), np.mean(red)
ok = share <= 3.0 and line >= 25
print("OK" if ok else "FAIL", f"points of the gaps that come and go by more than 8 levels: {share:.1f} % (at most 3), the red line's strength {line:.0f} (at least 25)")
sys.exit(0 if ok else 1)
