#!/usr/bin/env python3
"""gap_light_motion.py <prefix> <flight>[:<reference prefix>]...: pictures <prefix><flight>_0.png ... of the Viewport while the camera moves away from its start and back. Follows the six gaps of the
blue pyramid from the camera's place (four heights each) and counts how often a gap goes out and comes back, or flares and goes back, within five frames, by more than 8 levels. A slow fade counts nothing,
nor does a gap whose cubes are out of view. With a reference (the same flight with SSAA) only what goes beyond it counts: around the pyramid the gaps really open and close."""
import sys

import numpy as np
from PIL import Image

# pitch, yaw, distance, motion (z: along the view, x: sideways, y: up, o: around the pyramid), units or degrees a second, frames away, the first frame of the way back, the most that may blink in percent
FLIGHTS = {"0": (20, 1, 14, "z", -30, 40, 44, 3), "1": (8, 0, 14, "z", -30, 40, 44, 1), "2": (35, 0, 14, "z", -30, 40, 44, 5), "3": (20, 1, 18, "x", 10, 40, 44, 8), "4": (22, 1, 20, "y", 10, 40, 44, 8),
           "5": (20, -20, 20, "o", 40, 40, 44, 1), "6": (8, 0, 24, "z", -30, 12, 40, 5)}
W, H, X0, Y0 = 1060, 557, 429, 185   # the Viewport's picture in the window
FOCAL = (H / 2) / np.tan(np.radians(22.5))
CENTRE = np.array([-1.425, 2.0, 2.0])
GAPS = [(-2.475, 0), (-1.425, 0), (-0.375, 0), (-1.95, 1), (-0.9, 1), (-1.425, 2)]   # x, row
POINTS = np.array([[x, row + t, 2.5] for x, row in GAPS for t in np.linspace(0.12, 0.88, 16)])


def turn(pitch, yaw):
    p, y = -np.radians(pitch), -np.radians(yaw)
    c, s = np.cos, np.sin
    return np.array([[c(y), 0, s(y)], [0, 1, 0], [-s(y), 0, c(y)]]) @ np.array([[1, 0, 0], [0, c(p), -s(p)], [0, s(p), c(p)]])


def pose(flight, i):
    pitch, yaw, distance, how, speed, away, back, _ = FLIGHTS[flight]
    s = np.clip(min(i - 4, back + away - i), 0, away) * speed / 60.0
    r = turn(pitch, yaw + (s if how == "o" else 0))
    forward = r @ np.array([0, 0, -1.0])
    eye = CENTRE - forward * distance
    return r, eye + (forward * s if how == "z" else r @ np.array([s if how == "x" else 0, s if how == "y" else 0, 0]))


def colour(image, x, y):
    x, y = np.clip(x - 0.5, 0, W - 2.001), np.clip(y - 0.5, 0, H - 2.001)
    i, j = x.astype(int), y.astype(int)
    f, g = (x - i)[:, None], (y - j)[:, None]
    return (image[j, i] * (1 - f) + image[j, i + 1] * f) * (1 - g) + (image[j + 1, i] * (1 - f) + image[j + 1, i + 1] * f) * g


def gaps(prefix, flight):
    """The gaps' colour against the cubes beside them and whether both cubes are in view: frame, gap and height (, colour)"""
    level, seen = [], []
    for i in range(2, 85):
        image = np.asarray(Image.open(f"{prefix}{flight}_{i}.png").convert("RGB").crop((X0, Y0, X0 + W, Y0 + H)), dtype=np.float32)
        r, eye = pose(flight, i)
        v = (POINTS - eye) @ r
        x, y = W / 2 + FOCAL * v[:, 0] / -v[:, 2], H / 2 - FOCAL * v[:, 1] / -v[:, 2]
        across = np.array([colour(image, x + o, y) for o in range(-6, 7)])
        sides = np.concatenate([across[1:3], across[10:12]]).mean(0)
        level.append(((across[4:9] - sides).sum(0) / 2).reshape(24, 4, 3).mean(1))
        seen.append(((across[1, :, 2] - across[1, :, 0] > 45) & (across[11, :, 2] - across[11, :, 0] > 45)).reshape(24, 4).all(1))
    return np.array(level), np.array(seen)


def blinking(level):
    out = np.zeros(level.shape[:2])
    for t in range(1, len(level) - 1):
        before, after = level[max(t - 5, 0):t], level[t + 1:t + 6]
        out[t] = np.maximum(np.minimum(before.max(0), after.max(0)) - level[t], level[t] - np.maximum(before.min(0), after.min(0))).max(1)
    return out


failed = False
for flight in sys.argv[2:]:
    flight, _, reference = flight.partition(":")
    level, seen = gaps(sys.argv[1], flight)
    out, limit = blinking(level), FLIGHTS[flight][7]
    if reference:
        true = blinking(gaps(reference, flight)[0])
        out = np.maximum(out - np.array([true[max(t - 3, 0):t + 4].max(0) for t in range(len(true))]), 0)
    blinks = np.concatenate([out[t][seen[max(t - 5, 0):t + 6].all(0)] for t in range(4, len(level) - 2)])
    if len(blinks) < 300:
        sys.exit(f"FAIL flight {flight}: the pyramid is not where the camera should see it ({len(blinks)} values)")
    share = 100 * np.mean(blinks > 8)
    failed |= bool(share > limit)
    print("FAIL" if share > limit else "OK", f"flight {flight} ({FLIGHTS[flight][3]}): gaps that go out and come back{' more than with SSAA' if reference else ''} {share:.1f} % (at most {limit}), "
          f"the largest {blinks.max():.0f} levels")
sys.exit(1 if failed else 0)
