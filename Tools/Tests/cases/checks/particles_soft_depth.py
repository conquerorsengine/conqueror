#!/usr/bin/env python3
"""One large yellow particle, half of it 0.4 m in front of a cube, half of it over the open background. The particle fades within half its size
(1.5 m) in front of a surface, so the half over the cube has about a sixth of the strength. Nothing yellow = the shader read an empty depth
texture (Direct3D, Metal and WebGPU until 0.59.15: the particles were invisible); the same strength on both sides = the depth was not read.
usage: particles_soft_depth.py <picture: a screenshot of the editor window or of the player> [least ratio, 0.08; 0.03 with HDR off, where the finished
colours are blended: 0.050 against 0.181]"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import picture

w, h, rows = picture.read(sys.argv[1])
x0, x1 = int(0.3 * w), int(0.7 * w)                                   # inside the Game view
column = [0.0] * (x1 - x0)
for row in rows[int(0.2 * h):int(0.7 * h)]:
    red, blue = row[x0 * 3:x1 * 3:3], row[x0 * 3 + 2:x1 * 3:3]
    for x, (r, b) in enumerate(zip(red, blue)):
        if r - b > 12:
            column[x] += r - b - 12
step = [column[x + 6] - column[x] for x in range(len(column) - 6)]
edge = step.index(max(step)) + 3                                      # the cube's edge = the particle's centre
n = max(12, w // 48)
left, right = sum(column[max(0, edge - 4 - n):max(0, edge - 4)]), sum(column[edge + 4:edge + 4 + n])
ratio = left / right if right else 0.0
print("yellow over the background %.0f, over the cube %.0f, ratio %.3f" % (right, left, ratio))
if right < 40.0 * n:
    print("the particle is not there")
    sys.exit(1)
if not (float(sys.argv[2]) if len(sys.argv) > 2 else 0.08) < ratio < 0.5:
    print("the particle does not fade in front of the cube")
    sys.exit(1)
