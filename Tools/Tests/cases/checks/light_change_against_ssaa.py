# light_change_against_ssaa.py <work> <reference recording> <recording> <first frame> <last frame> <max. error of a frame> <max. mean error>
# The same path frame by frame, a light changes on the way: the mean difference to the reference (levels) of the worst frame and over all of them. A history that keeps the old light shows here
import glob
import re
import sys

import numpy as np
from PIL import Image

work, ref, name = sys.argv[1:4]
first, last = int(sys.argv[4]), int(sys.argv[5])
max_frame, max_mean = float(sys.argv[6]), float(sys.argv[7])


def frames(folder):
    return sorted(glob.glob(f"{work}/{folder}/**/*.png", recursive=True), key=lambda p: [int(x) for x in re.findall(r"\d+", p.split("/")[-1])])


def light(path):
    return np.asarray(Image.open(path).convert("RGB")).astype(np.float32) @ np.array([0.2126, 0.7152, 0.0722], np.float32)


a, b = frames(ref), frames(name)
if len(a) <= last or len(b) <= last:
    sys.exit(f"FAIL frames: {len(a)} / {len(b)}")
error = [float(np.abs(light(b[i]) - light(a[i])).mean()) for i in range(first, last + 1)]
worst = int(np.argmax(error))
result = f"{name}: worst frame {first + worst} {error[worst]:.2f} levels (<= {max_frame}), mean {np.mean(error):.2f} (<= {max_mean})"
if error[worst] > max_frame or np.mean(error) > max_mean:
    sys.exit("FAIL " + result)
print("OK " + result)
