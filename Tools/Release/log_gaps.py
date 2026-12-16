#!/usr/bin/env python3
"""log_gaps.py <Conqueror log> [seconds]: prints every place where the log stands still for more than <seconds> (default 1.5) and the line after it, plus
the first and last time stamp: shows where a slow start spends its time (a shader compile, a project load ...)."""
import re, sys, datetime
path = sys.argv[1]
limit = float(sys.argv[2]) if len(sys.argv) > 2 else 1.5
prev = None; first = None; last = None
for line in open(path, encoding="utf-8", errors="replace"):
    m = re.match(r"\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d+)\]", line)
    if not m:
        continue
    t = datetime.datetime.strptime(m.group(1), "%Y-%m-%d %H:%M:%S.%f")
    first = first or t; last = t
    if prev is not None and (t - prev[0]).total_seconds() > limit:
        print(f"  {(t - prev[0]).total_seconds():6.1f} s of waiting, after: {prev[1].strip()[:140]}")
        print(f"           then: {line.strip()[:140]}")
    prev = (t, line)
if first:
    print(f"  log spans {(last - first).total_seconds():.1f} s")
