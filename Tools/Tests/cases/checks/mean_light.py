#!/usr/bin/env python3
"""A standing picture must be as light as SSAA's: the mean of the game view in <mode> minus SSAA's, in levels, not below the mode's limit.
usage: mean_light.py <work dir> <ssaa prefix> <prefix>=<lowest difference>..."""
import glob
import sys
import numpy as np
from PIL import Image

work, ssaa = sys.argv[1:3]


def picture(prefix):
    files = sorted(glob.glob(f"{work}/{prefix}_*.png"))
    if not files:
        sys.exit(f"FAIL: no pictures {prefix}")
    size = Image.open(files[0]).size
    # the middle of the game view (without the HUD's rows at its edges)
    box = (int(size[0] * 0.25), int(size[1] * 0.24), int(size[0] * 0.76), int(size[1] * 0.70))
    return np.mean([np.asarray(Image.open(f).convert("RGB").crop(box)).astype(np.float64) for f in files], axis=0)


reference, bad = picture(ssaa), 0
if reference.std() < 10:
    sys.exit("FAIL: the picture shows nothing")
for spec in sys.argv[3:]:
    prefix, limit = spec.split("=")
    light = float((picture(prefix) - reference).mean())
    ok = light >= float(limit)
    bad += not ok
    print(f"{prefix}: {light:+.3f} levels against SSAA (at least {limit}) {'ok' if ok else 'FAIL'}")
sys.exit(1 if bad else 0)
