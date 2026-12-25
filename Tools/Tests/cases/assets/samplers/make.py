"""make.py <folder>: the images of the case ui_image_samplers (one file per filter / wrap mode / mipmap setting, so each has its own import settings)"""
import os
import struct
import sys
import zlib


def save(path, width, height, pixel):
    rows = b"".join(b"\0" + b"".join(bytes(pixel(x, y)) for x in range(width)) for y in range(height))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


out = sys.argv[1]
os.makedirs(out, exist_ok=True)
for filt in ("point", "bilinear"):
    for wrap in ("repeat", "clamp", "mirror"):
        for mips in ("true", "false"):
            save(os.path.join(out, f"s_{filt}_{wrap}_{mips}.png"), 2, 2, lambda x, y: (255, 0, 0, 255) if x == 0 else (0, 0, 255, 255))
# White lines 2 texels wide every 8: their average is 64
save(os.path.join(out, "lines.png"), 512, 512, lambda x, y: (255, 255, 255, 255) if x % 8 < 2 else (0, 0, 0, 255))
