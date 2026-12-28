#!/usr/bin/env python3
# corner_marks.py <picture> <width> <height>: has the picture this size, and is the red, green, blue and yellow square in its own corner?
import sys

import numpy as np
from PIL import Image

picture = np.asarray(Image.open(sys.argv[1]).convert("RGB")).astype(int)
h, w = picture.shape[:2]
if (w, h) != (int(sys.argv[2]), int(sys.argv[3])):
    sys.exit(f"FAIL the picture is {w}x{h}, the window {sys.argv[2]}x{sys.argv[3]}")
r, g, b = (picture[..., i] for i in range(3))
marks = {
    "top left": (r > 200) & (g < 60) & (b < 60),
    "top right": (g > 200) & (r < 60) & (b < 60),
    "bottom left": (b > 200) & (r < 60) & (g < 60),
    "bottom right": (r > 200) & (g > 200) & (b < 60),
}
wrong = []
for name, mask in marks.items():
    half = mask[: h // 2] if "top" in name else mask[h // 2:]
    part = half[:, : w // 2] if "left" in name else half[:, w // 2:]
    print(f"{name}: {part.sum()} pixels in its corner, {mask.sum()} in the picture")
    if part.sum() < 200 or part.sum() < 0.98 * mask.sum():
        wrong.append(name)
sys.exit("FAIL not in its corner: " + ", ".join(wrong)) if wrong else print("OK")
