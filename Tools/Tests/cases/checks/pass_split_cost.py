"""pass_split_cost.py <folder with <view>_off.json / <view>_on.json of the frame profiler>: what the split of the scene pass costs (scene_pass_split_no_wait)

Two medians over the last 60 frames, on against off: the main thread's work per frame (everything except the wait for the frame limit) and the GPU time from the
first to the last draw of the opaque scene. 25 December, with a submission per batch: the GPU time 6 to 8 times as long, the main thread +2 to +3 ms."""
import json
import sys
from pathlib import Path
from statistics import median

FRAMES = 60


def load(path):
    events = [e for e in json.loads(path.read_text())["traceEvents"] if e.get("ph") == "X"]
    presents = sorted((e["ts"], e["ts"] + e["dur"]) for e in events if e["name"].startswith("Present"))
    if len(presents) < 20:
        sys.exit(f"FAIL {path.name}: only {len(presents)} frames")
    # From the end of one present to the start of the next
    work = [(b[0] - a[1]) / 1000 for a, b in zip(presents, presents[1:])][-FRAMES:]
    # GPU times are listed at the frame they belong to; the scene pass is drawn once per frame
    opaque = [e["dur"] / 1000 for e in sorted(events, key=lambda e: e["ts"]) if e.get("cat") == "GPU" and e["name"] == "Opaque"][-FRAMES:]
    return median(work), median(opaque) if opaque else 0.0


bad = False
for view in ("viewport", "play"):
    (cpu_off, gpu_off), (cpu_on, gpu_on) = (load(Path(sys.argv[1]) / f"{view}_{state}.json") for state in ("off", "on"))
    ok = cpu_on - cpu_off < 1.0 and gpu_on < 1.75 * gpu_off + 0.3
    bad |= not ok
    print(f"{'ok  ' if ok else 'FAIL'} {view}: main thread {cpu_off:.2f} -> {cpu_on:.2f} ms (limit +1.0), GPU opaque {gpu_off:.2f} -> {gpu_on:.2f} ms (limit x1.75 + 0.3)")
sys.exit(1 if bad else 0)
