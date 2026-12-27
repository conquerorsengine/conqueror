#!/usr/bin/env python3
# sky_points.py <picture> <most mean difference> <most difference> [write]: the brightness of 40 places of the sky (8 x 8 pixels each) against the values below
# (OpenGL on Linux, an RX 580): the clouds of clouds_same_everywhere have to be the same on every graphics card and API
import sys
import numpy as np
from PIL import Image

EXPECTED = [
    145.5, 146.0, 155.6, 177.0, 180.0, 155.4, 206.4, 223.8, 210.3, 173.0,
    163.4, 170.4, 181.8, 202.9, 210.6, 169.2, 155.7, 169.8, 181.8, 179.2,
    199.4, 181.6, 206.1, 183.4, 160.2, 168.4, 213.8, 196.1, 202.7, 170.1,
    157.7, 170.9, 152.5, 182.3, 163.2, 176.2, 172.4, 158.2, 183.1, 173.5]

p = np.asarray(Image.open(sys.argv[1]).convert("RGB"), float) @ np.array([0.299, 0.587, 0.114])
now = [float(p[y - 4:y + 4, x - 4:x + 4].mean()) for y in (245, 270, 295, 320) for x in range(470, 1370, 90)]
if "write" in sys.argv:
    print("EXPECTED = [" + ", ".join(f"{v:.1f}" for v in now) + "]")
    sys.exit(0)
off = [abs(a - b) for a, b in zip(now, EXPECTED)]
ok = len(now) == len(EXPECTED) and sum(off) / len(off) <= float(sys.argv[2]) and max(off) <= float(sys.argv[3])
print(f"clouds: {len(off)} places, {sum(off) / len(off):.2f} levels off on average (most {sys.argv[2]}), {max(off):.2f} at one place (most {sys.argv[3]}): {'ok' if ok else 'WRONG'}")
sys.exit(0 if ok else 1)
