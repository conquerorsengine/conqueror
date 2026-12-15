#!/usr/bin/env python3
"""Release / CI check: how long a program took from its first log line to the moment it is usable (0.59.0: 77 seconds in a white window on an Intel HD 620).
usage: startup_time.py <Conqueror.log> "<marker text>" <budget seconds>
The marker is a log line that appears when the program is ready (Launcher: "LauncherLayer: Initialization complete", editor: "First frame shown")."""
import re, sys
from datetime import datetime

log, marker, budget = sys.argv[1], sys.argv[2], float(sys.argv[3])
stamp = re.compile(r"^\[(\d{4}-\d\d-\d\d) (\d\d:\d\d:\d\d\.\d+)\]")
first = ready = None
for line in open(log, encoding="utf-8", errors="replace"):
    m = stamp.match(line)
    if not m:
        continue
    t = datetime.strptime(m.group(1) + " " + m.group(2), "%Y-%m-%d %H:%M:%S.%f")
    if first is None:
        first = t
    if ready is None and marker in line:
        ready = t
        break
if first is None or ready is None:
    print(f"STARTUP: the marker '{marker}' never appeared in {log}")
    sys.exit(1)
seconds = (ready - first).total_seconds()
print(f"STARTUP: {seconds:.1f} s until '{marker}' (budget {budget:.0f} s)")
sys.exit(0 if seconds <= budget else 1)
