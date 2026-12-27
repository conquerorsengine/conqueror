#!/usr/bin/env python3
# taa_check_picture.py <folder> rect=x0,y0,x1,y1 least=<share> <name> ...: the pictures <folder>/<name>_*.png of screenshot_frames, taken with r.TAAMoveRegions 2:
# no magenta pixel (the two programs of TAA do not agree there), and in half of the frames at least that share of the picture drawn by the short program (it is
# shown at a quarter of its brightness: the pixels below 0.45 of the picture's 95th percentile)
import glob, os, sys
import numpy as np
from PIL import Image

folder, rect, least, bad = sys.argv[1], None, 0.0, False
for word in sys.argv[2:]:
    if word.startswith("rect="):
        rect = [int(v) for v in word[5:].split(",")]
    elif word.startswith("least="):
        least = float(word[6:])
    else:
        files = sorted(glob.glob(os.path.join(folder, glob.escape(word) + "_*.png")), key=lambda f: int(f.rsplit("_", 1)[1][:-4]))
        magenta, dark = 0, []
        for f in files:
            p = np.asarray(Image.open(f).convert("RGB")).astype(int)[rect[1]:rect[3], rect[0]:rect[2]]
            magenta += int(((p[..., 0] > 200) & (p[..., 2] > 200) & (p[..., 1] < 90)).sum())
            light = p.max(2)
            dark.append(float((light < 0.45 * np.percentile(light, 95)).mean()))
        ok = len(files) > 0 and magenta == 0 and float(np.median(dark)) >= least
        print(f"{word}: {len(files)} frames, {magenta} magenta pixels, the short form draws {100 * float(np.median(dark or [0.0])):.0f} %: {'ok' if ok else 'WRONG'}")
        bad = bad or not ok
sys.exit(1 if bad else 0)
