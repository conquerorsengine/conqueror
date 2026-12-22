#!/usr/bin/env python3
"""Liste 4 item 4 (the user's photo of 22 December): pushing the pyramid's top cube over its edge, seen steeply from above, TAA showed a hatched
light band on the cube under it, right below the pushed cube's edge (SSAA shows a smooth dark occlusion there). In the contact region over the
first 21 frames of the push: the high-frequency energy (mean |Laplacian|) of TAA's image relative to SSAA's of the same frame (the hatching adds
high frequency) and the pixels more than 16 levels off SSAA. usage: contact_hatch.py <work dir> <max HF ratio> <max pixels off>"""
import sys
import numpy as np
from PIL import Image

d, max_ratio, max_off = sys.argv[1], float(sys.argv[2]), float(sys.argv[3])

def region(p):
    im = Image.open(p).convert("RGB")
    w, h = im.size
    box = (int(760 / 1920 * w), int(480 / 1043 * h), int(1240 / 1920 * w), int(640 / 1043 * h))
    return np.asarray(im.crop(box)).astype(np.float32)

def hf(a):
    g = a.mean(axis=2)
    return np.abs(4 * g[1:-1, 1:-1] - g[:-2, 1:-1] - g[2:, 1:-1] - g[1:-1, :-2] - g[1:-1, 2:]).mean()

ratios, offs = [], []
for f in range(21):
    t, s = region(f"{d}/hatch_taa_{f}.png"), region(f"{d}/hatch_ssaa_{f}.png")
    ratios.append(hf(t) / max(hf(s), 1e-3))
    offs.append(float((np.abs(t - s).max(axis=2) > 16).sum()))
r, o = float(np.mean(ratios)), float(np.mean(offs))
print(f"contact hatch: TAA / SSAA high frequency mean {r:.3f} (max {max(ratios):.3f}), pixels > 16 levels off SSAA mean {o:.0f} "
      f"(limits {max_ratio} / {max_off:.0f})")
sys.exit(0 if r <= max_ratio and o <= max_off else 1)
