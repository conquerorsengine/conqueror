#!/usr/bin/env python3
"""perf_passes_fps: the average cost of every render pass from the frame profiler's Chrome trace exports (viewport.json, game.json).
GPU passes come from the GL timestamp queries (tid 2), CPU samples from the profiler scopes (tid 1). Only the last N frames of each
export are used (the earlier ones are the settle frames before the view was in front). The nesting is shown by indentation (a pass
inside another one: "Scene View" > "Scene 3D" > "Shadows"); "self" is the time not covered by a child pass.
usage: perf_passes.py <folder with viewport.json / game.json> [frames, default 120]"""
import json
import os
import sys

folder = sys.argv[1]
want = int(sys.argv[2]) if len(sys.argv) > 2 else 120


def analyse(path):
    ev = json.load(open(path))["traceEvents"]
    frames = []   # [frame event, [cpu events], [gpu events]]
    for e in ev:
        if e["cat"] == "Frame":
            frames.append([e, [], []])
        elif frames:
            (frames[-1][2] if e["tid"] == 2 else frames[-1][1]).append(e)
    # the newest frames have no GPU timings yet (they resolve a few frames later)
    while frames and not frames[-1][2]:
        frames.pop()
    frames = frames[-want:]
    n = max(len(frames), 1)
    gpu, cpu, order = {}, {}, {}
    frame_ms = sum(f[0]["dur"] for f in frames) / 1000.0 / n
    gpu_ms = 0.0
    for f, cs, gs in frames:
        # nesting by time containment (the samples come in begin order)
        stack = []
        for g in gs:
            s, d = g["ts"], g["dur"]
            while stack and s >= stack[-1][1] - 1e-3:
                stack.pop()
            path = tuple(x[2] for x in stack) + (g["name"],)
            tot = gpu.setdefault(path, [0.0, 0.0])
            tot[0] += d / 1000.0
            if stack:
                gpu[tuple(x[2] for x in stack)][1] += d / 1000.0
            else:
                gpu_ms += d / 1000.0
            order.setdefault(path, len(order))
            stack.append((s, s + d, g["name"]))
        for c in cs:
            cpu[c["name"]] = cpu.get(c["name"], 0.0) + c["dur"] / 1000.0
    return frames, n, frame_ms, gpu_ms, gpu, cpu, order


ok = True
for view in ("viewport", "game"):
    path = os.path.join(folder, view + ".json")
    if not os.path.exists(path):
        print("missing", path)
        ok = False
        continue
    frames, n, frame_ms, gpu_ms, gpu, cpu, order = analyse(path)
    print(f"== {view}: {len(frames)} frames, CPU frame {frame_ms:.2f} ms (~{1000.0 / max(frame_ms, 1e-6):.1f} FPS), top-level GPU passes {gpu_ms / n:.2f} ms")
    print("  GPU passes (average ms per frame; self = not inside a child pass):")
    for path in sorted(gpu, key=lambda p: order[p]):
        tot, child = gpu[path]
        print(f"  {'  ' * (len(path) - 1)}{path[-1]:<{40 - 2 * (len(path) - 1)}} {tot / n:9.3f}   self {(tot - child) / n:9.3f}")
    print("  GPU passes by self time, largest first:")
    for path in sorted(gpu, key=lambda p: -(gpu[p][0] - gpu[p][1]))[:25]:
        tot, child = gpu[path]
        print(f"    {(tot - child) / n:9.3f}  {' > '.join(path)}")
    print("  CPU samples (average ms per frame, largest first):")
    for name, v in sorted(cpu.items(), key=lambda kv: -kv[1])[:30]:
        print(f"    {v / n:9.3f}  {name}")
    if len(frames) < 10:
        ok = False
sys.exit(0 if ok else 1)
