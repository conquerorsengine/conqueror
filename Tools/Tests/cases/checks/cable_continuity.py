#!/usr/bin/env python3
"""Liste 3 item 12 (ArchViz: the pendant lamp's cable flickers while moving): the cable is tracked from frame to frame (the darkest thin vertical line in
rows 60..150 near its last column); its continuity = the share of rows where it is darker than its surroundings by more than 12 levels. While the camera
walks forward (frames 44-58, before the perspective shortens the cable out of the window) it must stay above the limit in every frame.
usage: cable_continuity.py <recording folder> <min continuity>"""
import glob, sys
import numpy as np
from PIL import Image

folder, limit = sys.argv[1], float(sys.argv[2])
dirs = sorted(glob.glob(folder + "/Recording_*/"))
frames = sorted(glob.glob(dirs[-1] + "frame_*.png")) if dirs else sorted(glob.glob(folder + "/frame_*.png"))
if len(frames) < 90:
    print("only %d frames" % len(frames)); sys.exit(1)
def lum(f):
    a = np.asarray(Image.open(f).convert("RGB")).astype(np.float32)
    return a @ np.array([0.299, 0.587, 0.114], np.float32)
# the cable's first column: the darkest thin vertical line of the still frame
L0 = lum(frames[30])[60:150, :700]
bg0 = (np.roll(L0, 8, 1) + np.roll(L0, -8, 1) + np.roll(L0, 10, 1) + np.roll(L0, -10, 1)) / 4
col = int(np.argmax(((bg0 - L0) > 12).mean(axis=0)))
vals = {}
for i in range(30, 62):
    L = lum(frames[i])[60:150, :700]
    bg = (np.roll(L, 8, 1) + np.roll(L, -8, 1) + np.roll(L, 10, 1) + np.roll(L, -10, 1)) / 4
    frac = ((bg - L) > 12).mean(axis=0)
    lo, hi = max(col - 14, 10), col + 15
    col = lo + int(np.argmax(frac[lo:hi]))
    vals[i] = float(frac[col])
walk = [vals[i] for i in range(44, 59)]
print("cable continuity: still %.2f, walking frames 44-58: mean %.2f min %.2f (limit %.2f)" % (np.mean([vals[i] for i in range(30, 44)]), np.mean(walk), np.min(walk), limit))
sys.exit(0 if np.min(walk) >= limit else 1)
