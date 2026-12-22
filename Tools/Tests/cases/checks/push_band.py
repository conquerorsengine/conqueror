#!/usr/bin/env python3
"""Liste 4 item 4: the light band in front of a pushed cube. The mean number of pixels in the contact region that are more than 8 levels brighter
with TAA than with SSAA, over the push (frames 10-32). usage: push_band.py <work dir> <limit>"""
import sys
import numpy as np
from PIL import Image

d, limit = sys.argv[1], float(sys.argv[2])
def lum(p):
    im = Image.open(p).convert("L")
    w, h = im.size
    return np.asarray(im.crop((int(.38 * w), int(.62 * h), int(.54 * w), int(.71 * h)))).astype(np.float32)
counts = [int(((lum("%s/band_taa_%d.png" % (d, i)) - lum("%s/band_ssaa_%d.png" % (d, i))) > 8).sum()) for i in range(10, 34, 2)]
mean = sum(counts) / len(counts)
print("push band: pixels > 8 levels brighter than SSAA per frame: mean %.0f (limit %.0f) %s" % (mean, limit, counts))
sys.exit(0 if mean <= limit else 1)
