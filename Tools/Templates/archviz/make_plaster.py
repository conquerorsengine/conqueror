#!/usr/bin/env python3
"""The white painted plaster texture of the Archviz template: the fine detail of the Poly Haven painted_plaster_wall (CC0) texture is kept,
its colour moved to a neutral, slightly warm white (linear albedo ~0.7, real white interior wall paint).

Usage: make_plaster.py <painted_plaster_wall.jpg> <output .jpg>
"""
import sys

import numpy as np
from PIL import Image, ImageFilter

WHITE = np.array([0.885, 0.875, 0.855])     # the sRGB base (linear ~0.76 / 0.74 / 0.71)


def main():
    src, out = sys.argv[1:3]
    img = Image.open(src).convert("L")
    lum = np.asarray(img, float) / 255.0
    low = np.asarray(img.filter(ImageFilter.GaussianBlur(48)), float) / 255.0
    detail = lum - low                        # the fine plaster texture
    broad = low - low.mean()                  # broad blotches (paint unevenness)
    v = 0.55 * detail + 0.25 * broad
    rgb = np.clip(WHITE[None, None, :] + v[..., None], 0.0, 1.0)
    Image.fromarray((rgb * 255).astype(np.uint8)).save(out, quality=88)
    print(out, rgb.reshape(-1, 3).mean(0).round(3))


if __name__ == "__main__":
    main()
