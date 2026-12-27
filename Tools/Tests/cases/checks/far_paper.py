# far_paper.py <folder>: in paper_*.png every green paper lies whole before its red board (far_paper_in_front.txt)
import glob
import os
import sys

import numpy as np
from PIL import Image

failed = False
shots = sorted(glob.glob(os.path.join(sys.argv[1], "paper_*.png")))
for shot in shots:
    a = np.asarray(Image.open(shot).convert("RGB")).astype(int)
    a = a[190:780, 432:1526]   # (the picture alone: the toolbar has a red button)
    red = (a[..., 0] > 100) & (a[..., 0] > 3 * a[..., 1]) & (a[..., 0] > 3 * a[..., 2])
    green = (a[..., 1] > 100) & (a[..., 1] > 2 * a[..., 0]) & (a[..., 1] > 2 * a[..., 2])
    columns = np.flatnonzero((red | green).sum(axis=0) > 10)
    parts = np.split(columns, np.flatnonzero(np.diff(columns) > 1) + 1)
    boards = [p for p in parts if len(p) > 40]
    line = []
    for p in boards:
        x0, x1 = p[0], p[-1] + 1
        rows = np.flatnonzero((red | green)[:, x0:x1].sum(axis=1) > 10)
        y0, y1 = rows[0], rows[-1] + 1
        # The paper covers the middle 80 %; the middle 70 % are looked at
        dx, dy = int(0.15 * (x1 - x0)), int(0.15 * (y1 - y0))
        inner = (slice(y0 + dy, y1 - dy), slice(x0 + dx, x1 - dx))
        n = red[inner].size
        wrong = n - int(green[inner].sum())
        line.append(f"{wrong}/{n}")
        failed |= wrong > 0
    print(os.path.basename(shot), "pixels of the paper that are not green:", ", ".join(line))
    failed |= len(boards) != 4
print("FAIL" if failed or len(shots) != 5 else "ok")
sys.exit(1 if failed or len(shots) != 5 else 0)
