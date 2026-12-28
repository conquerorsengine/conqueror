#!/usr/bin/env python3
"""fly_back_gaps.py <reference prefix> <prefix>: pictures <prefix>_0.png ... of the Viewport while the camera flies 14 m towards the pyramid and back (half a metre a frame). Finds the six gaps
between its cubes in every picture from the camera's place and compares their brightness with the reference's (SSAA): on the way back no gap may be more than 8.5 levels darker or lighter, on the
way there not more than 6."""
import sys

import numpy as np
from PIL import Image

W, H, X0, Y0 = 1099, 595, 429, 185   # the Viewport's picture in the window
focal = (H / 2) / np.tan(np.radians(22.5))
pitch, yaw = -0.30369, -0.03124
turn = np.array([[np.cos(yaw), 0, np.sin(yaw)], [0, 1, 0], [-np.sin(yaw), 0, np.cos(yaw)]]) @ np.array([[1, 0, 0], [0, np.cos(pitch), -np.sin(pitch)], [0, np.sin(pitch), np.cos(pitch)]])
forward, start = turn @ np.array([0, 0, -1.0]), np.array([-1.4496, 8.6871, 25.8420])
gaps = [(-2.475, 0.05, 0.95), (-1.425, 0.05, 0.95), (-0.375, 0.05, 0.95), (-1.95, 1.05, 1.95), (-0.9, 1.05, 1.95), (-1.425, 2.05, 2.95)]
points = np.array([[x, y, 2.5] for x, low, high in gaps for y in np.linspace(low + 0.08, high - 0.08, 20)])


def picture(prefix, i):
    return np.asarray(Image.open(f"{prefix}_{i}.png").convert("L").crop((X0, Y0, X0 + W, Y0 + H)), dtype=np.float32)


def bright(image, x, y):
    x, y = x - 0.5, y - 0.5
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    f, g = x - i, y - j
    return (image[j, i] * (1 - f) + image[j, i + 1] * f) * (1 - g) + (image[j + 1, i] * (1 - f) + image[j + 1, i + 1] * f) * g


def legs(prefix):
    """The brightness of each gap in the frames of the way there and of the way back"""
    last, way, steps, there, back = None, 0.0, 0, [], []
    for i in range(66):
        image = picture(prefix, i)
        if last is not None and np.abs(image - last)[:150].mean() > 1.0:
            steps += 1
            way += 0.5 if steps <= 28 else -0.5
        last = image
        v = (points - (start + forward * way)) @ turn
        x, y = W / 2 + focal * v[:, 0] / -v[:, 2], H / 2 - focal * v[:, 1] / -v[:, 2]
        value = np.mean([bright(image, x + o, y) for o in (-1, 0, 1)], 0).reshape(6, 20).mean(1)
        if 3 < steps <= 28:
            there.append(value)
        elif 31 < steps <= 56:
            back.append(value)
    return np.array(there), np.array(back), steps


reference, tested = legs(sys.argv[1]), legs(sys.argv[2])
if reference[2] != 56 or tested[2] != 56:
    sys.exit(f"FAIL the camera moved in {reference[2]} and {tested[2]} frames, not 56")
bad = False
for name, a, b, limit in (("there", tested[0], reference[0], 6.0), ("back", tested[1], reference[1], 8.5)):
    off = (a - b).mean(0)
    ok = np.abs(off).max() <= limit
    bad |= not ok
    print("OK" if ok else "FAIL", name, "brightness against SSAA per gap", " ".join(f"{v:.1f}" for v in off), f"(at most {limit})")
sys.exit(1 if bad else 0)
