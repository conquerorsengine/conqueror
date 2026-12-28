# moving_board_rim.py <work> <reference recording> <recording> <first frame> <last frame> <max. pixels in a frame> <max. pixels in all frames>
# The FPS template's moving target boards on a walk: wood coloured pixels outside a board. Its wood ends in a thin dark frame; a pixel counts that is redder (red against blue) by 14 levels
# than the reddest pixel of the same 3x3 in the SSAA recording. The picture's lowest 28 % (the weapon) and the text at the top stay out
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
first, last, most_frame, most_all = (int(v) for v in sys.argv[4:8])


def frames(folder):
    return sorted(glob.glob(f"{work}/{folder}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def red(path):
    a = np.asarray(Image.open(path).convert("RGB")).astype(np.int32)
    return (a[:, :, 0] - a[:, :, 2])[int(a.shape[0] * 0.08): int(a.shape[0] * 0.72)]


a, b = frames(ref), frames(name)
if len(a) <= last or len(b) <= last:
    sys.exit(f"FAIL frames: {len(a)} / {len(b)}")
counts = []
for i in range(first, last + 1):
    p = np.pad(red(a[i]), 1, mode="edge")
    reddest = np.max([p[1 + y:p.shape[0] - 1 + y, 1 + x:p.shape[1] - 1 + x] for y in (-1, 0, 1) for x in (-1, 0, 1)], 0)
    counts.append(int((red(b[i]) > reddest + 14).sum()))
worst = int(np.argmax(counts))
text = f"{name}: wood outside the boards in all frames {sum(counts)} (<= {most_all}), most {counts[worst]} (<= {most_frame}) in frame {worst + first}"
ok = sum(counts) <= most_all and counts[worst] <= most_frame
print(("OK " if ok else "FAIL ") + text)
sys.exit(0 if ok else f"FAIL {text}")
