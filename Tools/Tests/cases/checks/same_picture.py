#!/usr/bin/env python3
# same_picture.py <folder> run=<n> [rect=x0,y0,x1,y1] <a>=<b> <c>!=<d> ...: for a test that runs in two editors (matrix 0 / 1): compares after the
# second one the pictures <folder>/<name>_*.png of screenshot_frames. a=b: identical in every pixel of every frame; c!=d: at least 200 pixels differ
import glob, os, sys
import numpy as np
from PIL import Image

folder, words, rect = sys.argv[1], sys.argv[2:], None
if "run=0" in words:
    sys.exit(0)


def frames(name):
    return sorted(glob.glob(os.path.join(folder, glob.escape(name) + "_*.png")), key=lambda f: int(f.rsplit("_", 1)[1][:-4]))


def load(file):
    p = np.asarray(Image.open(file).convert("RGB")).astype(int)
    return p[rect[1]:rect[3], rect[0]:rect[2]] if rect else p


bad = False
for word in words:
    if word.startswith("run="):
        continue
    if word.startswith("rect="):
        rect = [int(v) for v in word[5:].split(",")]
        continue
    same = "!=" not in word
    a, b = (frames(n) for n in word.split("=" if same else "!="))
    count = most = 0
    for x, y in zip(a, b):
        d = np.abs(load(x) - load(y)).max(2)
        count, most = count + int((d > 0).sum()), max(most, int(d.max()))
    ok = len(a) == len(b) > 0 and (count == 0 if same else count >= 200)
    print(f"{word}: {len(a)} / {len(b)} frames, {count} pixels differ, at most {most} levels: {'ok' if ok else 'WRONG'}")
    bad = bad or not ok
sys.exit(1 if bad else 0)
