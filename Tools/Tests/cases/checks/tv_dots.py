#!/usr/bin/env python3
"""Liste 3 items 9 / 11 (ArchViz TV wall and screen reflection looked dotted while moving): the share of single-pixel dots on the TV screen
while walking west / strafing, from the recorded frames. A dot = a pixel whose horizontal AND vertical neighbours deviate in the same direction by
more than 2 levels (edges do not count). The TV region = the dark pixels (luminance < 40) of the still frame, eroded.
usage: tv_dots.py <recording folder> <limit percent>"""
import glob, sys
import numpy as np
from PIL import Image

folder, limit = sys.argv[1], float(sys.argv[2])
dirs = sorted(glob.glob(folder + "/Recording_*/"))
frames = sorted(glob.glob(dirs[-1] + "frame_*.png")) if dirs else sorted(glob.glob(folder + "/frame_*.png"))
if len(frames) < 150:
    print("only %d frames" % len(frames)); sys.exit(1)

def lum(f):
    a = np.asarray(Image.open(f).convert("RGB")).astype(np.float32)
    return a @ np.array([0.299, 0.587, 0.114], np.float32)

def erode(m, r):
    o = m.copy()
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            o &= np.roll(np.roll(m, dy, 0), dx, 1)
    return o

H, W = lum(frames[5]).shape
def tv_mask(L):
    m = np.zeros(L.shape, bool)
    y0, y1, x0, x1 = int(0.45 * H), int(0.68 * H), int(0.5 * W), int(0.8 * W)
    m[y0:y1, x0:x1] = L[y0:y1, x0:x1] < 120   # the TV screen is darker than the wall around it
    return erode(m, 3)
if tv_mask(lum(frames[5])).sum() < 1500:
    print("the TV region was not found (%d pixels)" % tv_mask(lum(frames[5])).sum()); sys.exit(1)
res = {}
for name, a, b in (("still", 5, 39), ("walkW", 42, 82), ("walkA", 142, 182)):
    v = []
    for i in range(a, min(b, len(frames) - 1) + 1):
        L = lum(frames[i]); mask = tv_mask(L)
        if mask.sum() < 500: continue
        dh = L[1:-1, 1:-1] - (L[1:-1, :-2] + L[1:-1, 2:]) / 2
        dv = L[1:-1, 1:-1] - (L[:-2, 1:-1] + L[2:, 1:-1]) / 2
        dot = (np.sign(dh) == np.sign(dv)) & (np.minimum(abs(dh), abs(dv)) > 2.0)
        v.append(dot[mask[1:-1, 1:-1]].mean() * 100)
    res[name] = float(np.mean(v))
print("TV dots %%: still %.2f walkW %.2f walkA %.2f (limit %.2f)" % (res["still"], res["walkW"], res["walkA"], limit))
sys.exit(0 if max(res["walkW"], res["walkA"]) <= limit else 1)
