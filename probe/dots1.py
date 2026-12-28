"""dots1.py <x0,y0,x1,y1> <picture>...: pixels with a strong colour among grey ones (a picture without a reference)"""
import os
os.environ["OPENBLAS_NUM_THREADS"] = "1"
import resource, sys
resource.setrlimit(resource.RLIMIT_AS, (3000 << 20,) * 2)
import numpy as np
from PIL import Image
r = tuple(map(int, sys.argv[1].split(',')))
for f in sys.argv[2:]:
    a = np.asarray(Image.open(f).convert('RGB').crop(r)).astype(np.int16)
    s = a.max(2) - a.min(2)
    grey = sum((np.roll(s, (y, x), (0, 1)) < 22).astype(int) for y in (-2, -1, 0, 1, 2) for x in (-2, -1, 0, 1, 2))
    red = (a[..., 0] == a.max(2)) & (np.abs(a[..., 1] - a[..., 2]) < 40)   # (the kerbs)
    m = (s > 45) & (grey >= 12) & ~red; m[:3] = m[-3:] = False; m[:, :3] = m[:, -3:] = False
    ys, xs = np.nonzero(m)
    print('/'.join(f.split('/')[-4:]), len(xs), [(int(x) + r[0], int(y) + r[1], a[y, x].tolist()) for y, x in list(zip(ys, xs))[:4]], flush=True)
