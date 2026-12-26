#!/usr/bin/env python3
"""A cube in the middle of the Viewport, two thirds of its height, in front of a red canvas that is switched off and on (Screen UI in Scene). On the cube the
two pictures are the same (the canvas is behind it), beside the cube they differ everywhere (the canvas is there). The same on both sides = the scene's depth
did not reach the Viewport's depth buffer, or the canvas was not drawn at all.
usage: scaled_depth.py <folder> <mode>...   reads <folder>/<mode>_off/frame_000000.png and <folder>/<mode>_on/frame_000000.png"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import picture


def changed(a, b, w, h, u0, u1):
    """The share of changed pixels between u0 and u1 (heights of the picture, from its middle), above the cube's middle (the gizmo and the icons are below)"""
    n = total = 0
    for y in range(int(0.30 * h), int(0.44 * h)):
        for x in range(int(0.5 * w + u0 * h), int(0.5 * w + u1 * h)):
            total += 1
            n += max(abs(a[y][x * 3 + c] - b[y][x * 3 + c]) for c in range(3)) > 12
    return 100.0 * n / max(total, 1)


bad = 0
for mode in sys.argv[2:]:
    w, h, off = picture.read(os.path.join(sys.argv[1], mode + "_off", "frame_000000.png"))
    w2, h2, on = picture.read(os.path.join(sys.argv[1], mode + "_on", "frame_000000.png"))
    if (w, h) != (w2, h2) or w < 0.95 * h:
        print("%s: the pictures have the sizes %d x %d and %d x %d" % (mode, w, h, w2, h2))
        bad = 1
        continue
    cube, beside = changed(off, on, w, h, -0.25, -0.08), changed(off, on, w, h, 0.38, 0.46)
    ok = cube <= 0.5 and beside >= 95.0
    bad |= not ok
    print("%s: %.2f %% changed on the cube (at most 0.5), %.2f %% beside it (at least 95)%s" % (mode, cube, beside, "" if ok else "  <- wrong"))
sys.exit(bad)
