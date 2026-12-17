#!/usr/bin/env python3
"""Liste 3 item 14 (the FPS template's pyramid looks skewed from the side): the cubes' positions in the template scene: every row is centred on the pyramid's
axis (x = -1.425), each row above is shifted by half a cube spacing (0.525 m), z is the same, so the pyramid is symmetric and what looks skewed from the side
is perspective (the user's pose is off the axis).
usage: pyramid_symmetric.py <Main.cqscene>"""
import re, sys
s = open(sys.argv[1], encoding="utf-8").read()
cubes = []
for e in re.split(r"\n  - Entity:", s):
    m = re.search(r"Tag: Cube (\d+)", e)
    if m:
        p = re.search(r"Position: \[([^\]]+)\]", e)
        cubes.append([float(x) for x in p.group(1).split(",")])
if len(cubes) != 10:
    print("expected 10 cubes, found %d" % len(cubes)); sys.exit(1)
rows = {}
for x, y, z in cubes:
    rows.setdefault(round(y, 3), []).append((x, z))
ok = True
for y in sorted(rows):
    xs = [x for x, z in rows[y]]; zs = {round(z, 3) for x, z in rows[y]}
    centre = sum(xs) / len(xs)
    gaps = sorted(xs)
    spacing = {round(b - a, 3) for a, b in zip(gaps, gaps[1:])}
    print("row y=%.1f: %d cubes, centre x %.3f, spacing %s, z %s" % (y, len(xs), centre, sorted(spacing), sorted(zs)))
    if abs(centre - (-1.425)) > 1e-3 or len(zs) != 1 or (spacing and spacing != {1.05}):
        ok = False
sys.exit(0 if ok else 1)
