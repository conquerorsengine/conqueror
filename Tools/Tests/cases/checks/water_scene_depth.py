#!/usr/bin/env python3
"""The share of shallow (turquoise) water in front of the cubes below the horizon: 16 % with the scene depth, 0.01 % when the shader reads an empty
depth texture (the water is almost transparent then).
usage: water_scene_depth.py <picture> [x0 y0 x1 y1]   the measured part in fractions; default: the Game view below the horizon in a screenshot of the
       editor window"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import picture

w, h, rows = picture.read(sys.argv[1])
x0, y0, x1, y1 = map(float, sys.argv[2:6]) if len(sys.argv) > 5 else (0.27, 0.52, 0.73, 0.70)
shallow = total = 0
for row in rows[int(y0 * h):int(y1 * h)]:
    part = row[int(x0 * w) * 3:int(x1 * w) * 3]
    shallow += sum(g - r > 30 and b - r > 45 for r, g, b in zip(part[0::3], part[1::3], part[2::3]))
    total += len(part) // 3
shallow *= 100.0 / total
print("shallow water %.2f %% of the area" % shallow)
sys.exit(0 if shallow > 5.0 else 1)
