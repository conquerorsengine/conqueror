#!/usr/bin/env python3
"""One large yellow particle, half of it 0.4 m in front of a cube, half of it over the open background. The particle fades within half its size
(1.5 m) in front of a surface, so the half over the cube has about a quarter of the strength. Nothing yellow = the shader read an empty depth
texture (Direct3D, Metal and WebGPU until 0.59.15: the particles were invisible); the same strength on both sides = the depth was not read.
usage: particles_soft_depth.py <screenshot of the editor window>"""
import sys
import numpy as np
from PIL import Image

a = np.asarray(Image.open(sys.argv[1]).convert("RGB")).astype(np.float64)
h, w = a.shape[:2]
part = a[int(0.2 * h):int(0.7 * h), int(0.3 * w):int(0.7 * w)]      # inside the Game view
column = np.clip(part[..., 0] - part[..., 2] - 12.0, 0, None).sum(0)
step = column[6:] - column[:-6]
edge = int(step.argmax()) + 3                                        # the cube's edge = the particle's centre
n = max(12, w // 48)
left, right = column[max(0, edge - 4 - n):edge - 4].sum(), column[edge + 4:edge + 4 + n].sum()
ratio = left / right if right else 0.0
print("yellow over the background %.0f, over the cube %.0f, ratio %.3f" % (right, left, ratio))
if right < 40.0 * n:
    print("the particle is not there"); sys.exit(1)
if not 0.08 < ratio < 0.5:
    print("the particle does not fade in front of the cube"); sys.exit(1)
