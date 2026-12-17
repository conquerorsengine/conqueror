#!/usr/bin/env python3
"""Liste 3 item 8 (edges look different while walking than standing still): the wall-top region's high frequency (mean absolute second difference,
horizontal + vertical) of every walking frame divided by that of the last still frame (frame 9). A ratio under the limit = the edges are softer
while moving than while still.
usage: hf_ratio.py <work dir> <prefix> <min mean ratio> [reference mean ratio of SSAA to print]"""
import sys
import numpy as np
from PIL import Image

d, p, limit = sys.argv[1], sys.argv[2], float(sys.argv[3])
def hf(i):
    a = np.asarray(Image.open("%s/%s_%d.png" % (d, p, i)).convert("L")).astype(np.float32)[240:520, 400:1440]
    return np.abs(a[2:] - 2 * a[1:-1] + a[:-2]).mean() + np.abs(a[:, 2:] - 2 * a[:, 1:-1] + a[:, :-2]).mean()
ref = hf(9)
v = [hf(i) / ref for i in range(12, 70)]
print("%s: walking / still high frequency: mean %.3f min %.3f (limit mean >= %.2f)" % (p, np.mean(v), np.min(v), limit))
sys.exit(0 if np.mean(v) >= limit else 1)
