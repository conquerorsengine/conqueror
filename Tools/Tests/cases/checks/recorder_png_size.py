#!/usr/bin/env python3
"""recorder_png_size.py <work folder>: the pictures of the recordings view/, hd/ (1280 x 720) and square/ (600 x 600) have the requested size, show the
same scene (mean colour of 16 x 9 fields) and the square ones have black bars above and below."""
import glob
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import picture


def first(name):
    files = sorted(glob.glob(os.path.join(sys.argv[1], name, "Recording_*", "frame_*.png")))
    if len(files) < 3:
        sys.exit("%s: %d pictures" % (name, len(files)))
    return picture.read(files[2])


def fields(rows, width):
    out, height = [], len(rows)
    for y in range(9):
        part = rows[y * height // 9:(y + 1) * height // 9]
        for x in range(16):
            a, b = x * width // 16, (x + 1) * width // 16
            for c in range(3):
                out.append(sum(sum(r[a * 3 + c:b * 3:3]) for r in part) / (len(part) * (b - a)))
    return out


ok = True
w, h, rows = first("view")
want = fields(rows, w)
for name, width, height in (("hd", 1280, 720), ("square", 600, 600)):
    pw, ph, p = first(name)
    scale = min(width / w, height / h)
    iw, ih = round(w * scale), round(h * scale)
    x, y = (width - iw) // 2, (height - ih) // 2
    bars = [v for r in p[:max(0, y - 1)] + p[y + ih + 1:] for v in r] + [v for r in p[y:y + ih] for v in r[:max(0, x - 1) * 3] + r[(x + iw + 1) * 3:]]
    diff = max(abs(a - b) for a, b in zip(want, fields([r[x * 3:(x + iw) * 3] for r in p[y:y + ih]], iw))) if (pw, ph) == (width, height) else 255
    good = (pw, ph) == (width, height) and diff < 4 and not any(bars)
    ok = ok and good
    print("%s: %d x %d (view %d x %d), largest difference of a field %.2f, brightest value in the bars %d%s" % (name, pw, ph, w, h, diff, max(bars or [0]), "" if good else "  <-- wrong"))
sys.exit(0 if ok else 1)
