# views_background.py <folder>: views_background.txt. Around a docked view's picture one pixel of the window behind it shows, beside the dark line between the
# docked windows. All along the picture's right and lower edge it has the window's background colour: no black, no rest of an earlier frame
import os
import sys

import numpy as np
from PIL import Image

BACKGROUND, LINE = (28, 29, 32), (13, 13, 15)
bad = False
for name in ("docked", "game", "floating", "smaller", "sky"):
    picture = np.asarray(Image.open(os.path.join(sys.argv[1], name + ".png")).convert("RGB")).astype(int)
    height, width = picture.shape[:2]

    def first_line(strip):
        found = np.nonzero((np.abs(strip - LINE).max(1) <= 1))[0]
        return int(found[0]) if len(found) else -1

    right = width // 2 + first_line(picture[height * 6 // 10, width // 2:])
    lower = height * 6 // 10 + first_line(picture[height * 6 // 10:, width * 6 // 10])
    edges = {"right": picture[height * 3 // 10:lower - 4, right - 1], "lower": picture[lower - 1, width * 6 // 10:right - 4]}
    for side, pixels in edges.items():
        wrong = int((np.abs(pixels - BACKGROUND).max(1) > 1).sum())
        ok = len(pixels) > 200 and wrong == 0
        bad |= not ok
        print(f"{name}: {side} edge, {len(pixels)} pixels, {wrong} without the background colour: {'ok' if ok else 'WRONG'}")
sys.exit(1 if bad else 0)
