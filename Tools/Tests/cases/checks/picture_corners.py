#!/usr/bin/env python3
# picture_corners.py <work> <reference recording> <recording> <first frame> <last frame> <max. difference>: is the picture as light in its lower corners as the reference (mean brightness of
# the frames, levels)? The vignette darkens them: a history or older samples brought from another place on the screen carry that place's vignette along
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
first, last, most = int(sys.argv[4]), int(sys.argv[5]), float(sys.argv[6])


def frames(folder):
    return sorted(glob.glob(f"{work}/{folder}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def corners(path):
    p = np.asarray(Image.open(path).convert("RGB")).astype(np.float32) @ np.array([0.2126, 0.7152, 0.0722], np.float32)
    h, w = p.shape
    return np.array([p[int(h * 0.935):, : int(w * 0.022)].mean(), p[int(h * 0.935):, int(w * 0.989):].mean()])


a, b = frames(ref), frames(name)
if len(a) <= last or len(b) <= last:
    sys.exit(f"FAIL frames: {len(a)} / {len(b)}")
d = np.mean([corners(b[i]) - corners(a[i]) for i in range(first, last + 1, 4)], 0)
text = f"{name}: lower corners left {d[0]:+.2f}, right {d[1]:+.2f} levels (at most {most})"
sys.exit("FAIL " + text) if np.abs(d).max() > most else print("OK " + text)
