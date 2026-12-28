#!/usr/bin/env python3
# taa_check_picture.py <folder> rect=x0,y0,x1,y1 least=<share> [allowed=<pixels>] [bright=<percentile>] <name> ...: the pictures <folder>/<name>_*.png of
# screenshot_frames, taken with r.TAAMoveRegions 2 or r.TAARegions 2: no magenta pixel (the two programs of TAA do not agree there; or no more than allowed in all
# of a name's pictures), and in half of the frames at least that share of the picture drawn by the short program (it is shown at a quarter of its brightness: the
# pixels below 0.45 of the picture's 95th percentile, or of another one where the whole program draws less than a twentieth)
# CQ_TEST_ROUNDING=1 (set where the processor draws, on GitHub): its compiler rounds the two programs differently, which gives single pixels all over the picture
# (measured: 0.08 % of a picture, at most 9 beside each other). There a picture may have 0.15 % of them and no group of more than 16; a fault in the choice of the
# regions or in the short program fills whole regions of 16 x 16 pixels
import glob, os, sys
import numpy as np
from PIL import Image

scattered = os.environ.get("CQ_TEST_ROUNDING") == "1"


def largest_group(mask):
    left, most = set(zip(*(v.tolist() for v in np.nonzero(mask)))), 0
    while left:
        todo, count = [left.pop()], 0
        while todo:
            y, x = todo.pop()
            count += 1
            for n in [(y + i, x + j) for i in (-1, 0, 1) for j in (-1, 0, 1)]:
                if n in left:
                    left.remove(n)
                    todo.append(n)
        most = max(most, count)
    return most


folder, rect, least, allowed, bright, bad = sys.argv[1], None, 0.0, 0, 95.0, False
for word in sys.argv[2:]:
    if word.startswith("rect="):
        rect = [int(v) for v in word[5:].split(",")]
    elif word.startswith("least="):
        least = float(word[6:])
    elif word.startswith("allowed="):
        allowed = int(word[8:])
    elif word.startswith("bright="):
        bright = float(word[7:])
    else:
        files = sorted(glob.glob(os.path.join(folder, glob.escape(word) + "_*.png")), key=lambda f: int(f.rsplit("_", 1)[1][:-4]))
        magenta, dark, single, most, group = 0, [], scattered, 0.0, 0
        for f in files:
            p = np.asarray(Image.open(f).convert("RGB")).astype(int)[rect[1]:rect[3], rect[0]:rect[2]]
            wrong = (p[..., 0] > 200) & (p[..., 2] > 200) & (p[..., 1] < 90)
            magenta += int(wrong.sum())
            if scattered:
                share, size = float(wrong.mean()), largest_group(wrong)
                single = single and share <= 0.0015 and size <= 16
                most, group = max(most, share), max(group, size)
            light = p.max(2)
            dark.append(float((light < 0.45 * np.percentile(light, bright)).mean()))
        ok = len(files) > 0 and (magenta <= allowed or single) and float(np.median(dark)) >= least
        print(f"{word}: {len(files)} frames, {magenta} magenta pixels, {f'at most {100 * most:.3f} % of a picture, {group} beside each other, ' if scattered and magenta else ''}the short form draws {100 * float(np.median(dark or [0.0])):.0f} %: {'ok' if ok else 'WRONG'}")
        bad = bad or not ok
sys.exit(1 if bad else 0)
