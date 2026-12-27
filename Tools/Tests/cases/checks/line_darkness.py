#!/usr/bin/env python3
# line_darkness.py <work dir> <reference> <picture> <x0> <x1> <y0> <y1> <least> <most>: a thin dark line that runs level through the box (rows y0 .. y1, the line between them):
# how far its darkest row lies below its surroundings, as a share of the reference's. Pictures <name>_<k>.png (screenshot_frames), the mean of all of them
import glob, sys, numpy as np
from PIL import Image
work, ref, pic = sys.argv[1:4]; x0, x1, y0, y1 = map(int, sys.argv[4:8]); least, most = map(float, sys.argv[8:10])
def depth(name):
    files = sorted(glob.glob(f"{work}/{name}_[0-9]*.png")); assert files, f"no {name}"
    rows = np.mean([np.asarray(Image.open(f).convert("RGB"), float)[y0:y1, x0:x1] @ np.array([.299, .587, .114]) for f in files], 0).mean(1)
    return (rows[0] + rows[-1]) / 2 - rows.min()
r, p = depth(ref), depth(pic); share = p / r
print(f"{'OK' if least <= share <= most else 'FAIL'} {pic}: the line is {p:.1f} levels deep, {ref} {r:.1f}: {share:.3f} ({least} .. {most})")
sys.exit(0 if least <= share <= most else 1)
