#!/usr/bin/env python3
# gap_depth.py <work> <least gap depth> <most gap error> <least seam depth> <most seam error>: aim_gaps_dark_tnis's frames, the aimed pyramid's vertical gaps
# (between the cubes) and horizontal seams (the texture's border): how deep the lines are against SSAA (1: the same) and the mean error on them (levels)
import sys
import numpy as np
from PIL import Image

work, limits = sys.argv[1], [float(v) for v in sys.argv[2:6]]


def load(name, k):
    p = np.asarray(Image.open(f"{work}/aimgap_{name}_{k}.png").convert("RGB"), float)
    return p[385:635, 715:975] @ np.array([0.299, 0.587, 0.114])


def lines(s, t, axis):
    a, b = np.roll(s, 2, axis), np.roll(s, -2, axis)
    dark = (a - s > 12) & (b - s > 12)
    dark[:3] = dark[-3:] = False
    dark[:, :3] = dark[:, -3:] = False
    depth = (0.5 * (np.roll(t, 2, axis) + np.roll(t, -2, axis)) - t)[dark].sum() / (0.5 * (a + b) - s)[dark].sum()
    return depth, np.abs(t - s)[dark].mean()


pairs = [(load("ssaa", k), load("tnis", k)) for k in range(3)]
gap = np.mean([lines(s, t, 1) for s, t in pairs], 0)
seam = np.mean([lines(s, t, 0) for s, t in pairs], 0)
ok = gap[0] >= limits[0] and gap[1] <= limits[1] and seam[0] >= limits[2] and seam[1] <= limits[3]
print(f"gaps {gap[0]:.3f} (least {limits[0]}) error {gap[1]:.2f} (most {limits[1]}), seams {seam[0]:.3f} (least {limits[2]}) error {seam[1]:.2f} (most {limits[3]}): {'ok' if ok else 'WRONG'}")
sys.exit(0 if ok else 1)
