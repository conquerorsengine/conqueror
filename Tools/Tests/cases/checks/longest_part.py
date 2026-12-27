"""longest_part.py <profile.json> <part of the frame> <limit in ms>: the longest time the main thread spent in one part in the last 60 frames of an exported
profile. A wait for the graphics card in the middle of a frame shows as one very long part, whatever the computer's speed"""
import json
import sys
from bisect import bisect_right
from collections import defaultdict

FRAMES = 60
path, part, limit = sys.argv[1], sys.argv[2], float(sys.argv[3])
events = [e for e in json.load(open(path))["traceEvents"] if e.get("ph") == "X" and e.get("cat") != "GPU"]
starts = sorted(e["ts"] for e in events if e["name"].startswith("Frame "))
if len(starts) < FRAMES:
    sys.exit(f"FAIL only {len(starts)} frames")
time = defaultdict(float)
for e in events:
    if e["name"] == part:
        time[bisect_right(starts, e["ts"] + 0.001) - 1] += e["dur"] / 1000
last = [time[i] for i in range(len(starts) - FRAMES, len(starts)) if i in time]
if len(last) < FRAMES // 2:
    sys.exit(f"FAIL {part} is in {len(last)} of the last {FRAMES} frames only")
over = sum(t > limit for t in last)
print(f"{'FAIL' if over else 'ok  '} {part}: longest {max(last):.2f} ms, {over} of {len(last)} frames over {limit:g} ms")
sys.exit(1 if over else 0)
