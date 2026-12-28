import resource
import sys
from pathlib import Path

resource.setrlimit(resource.RLIMIT_AS, (1 << 30, 1 << 30))
from PIL import Image

red = {}
for name in "abcd":
    picture = Image.open(sorted(Path(sys.argv[1], name).glob("*/frame_*.png"))[-1]).convert("RGB")
    pixels = picture.load()
    if name == "a":
        # How much redder the surface is than what lies behind it: a pixel at an edge belongs to the surface when it is covered by more than a half
        redder = sorted(pixels[x, y][0] - pixels[x, y][1] for y in range(picture.height) for x in range(picture.width))
        half = (redder[-len(redder) // 20] + redder[len(redder) // 2]) / 2
    red[name] = {(x, y) for y in range(picture.height) for x in range(picture.width) if pixels[x, y][0] - pixels[x, y][1] > half}
size = len(red["a"])
if size < 20000:
    sys.exit(f"FAIL the square is not drawn: {size} red pixels")
xs, ys = [p[0] for p in red["a"]], [p[1] for p in red["a"]]
left, right, top, bottom = min(xs), max(xs) + 1, min(ys), max(ys) + 1
scale = (right - left) / 4.0      # pixels a metre
bad = []
# m2 of 16: two holes of 4 and 0.4, an island of 1 in the first one; the comb without two gaps of 0.5 x 3
for name, share in (("a", 16.0), ("b", 12.6), ("c", 12.6), ("d", 13.0)):
    part = len(red[name]) / scale ** 2
    print(f"{name}: {part:.2f} m2, wanted {share}")
    if abs(part - share) > 0.15:
        bad.append(name)
if len(red["b"] ^ red["c"]) > 0.002 * size:
    bad.append(f"the turned outlines draw something else: {len(red['b'] ^ red['c'])} pixels")
# Up in the picture is -z
at = lambda x, z: (int(left + (x + 2.0) * scale), int(top + (z + 2.0) * scale))
for name, inside, outside in (("b", ((-1.75, 0.0), (-0.5, -0.5), (0.75, 0.0)), ((-1.25, -0.5), (0.25, 0.25), (1.25, 1.4))),
                              ("d", ((0.0, 1.0), (1.5, 1.5), (0.0, -1.5)), ((0.75, 0.5), (-0.75, 1.5)))):
    bad += [f"{name}: hole at {p}" for p in inside if at(*p) not in red[name]] + [f"{name}: drawn at {p}" for p in outside if at(*p) in red[name]]
sys.exit("FAIL " + ", ".join(bad) if bad else 0)
