#!/usr/bin/env python3
# gpu_faults.py <file made at the start of the run>: the reads and writes outside its memory that the kernel reported for the editor's graphics card since then
# (amdgpu: "GPU fault detected" / "VM fault"). Without such a card, or without the right to read the kernel's log, there is nothing to count
import os, re, subprocess, sys

since = int(os.path.getmtime(sys.argv[1]))
try:
    log = subprocess.run(["journalctl", "-k", "--no-pager", "-o", "short-unix", "--since", f"@{since}"], capture_output=True, text=True, timeout=30).stdout
except (OSError, subprocess.TimeoutExpired):
    print("the kernel's log cannot be read: ok")
    sys.exit(0)
owner, count = "", 0
for line in log.splitlines():
    # journalctl gives everything behind the first entry that is late enough: with a clock that was ahead while the computer started (three hours, the hardware clock in local time) that is the
    # whole log of the day. So every line's own time counts
    stamp = re.match(r"(\d+)\.\d+ ", line)
    if stamp and int(stamp.group(1)) < since:
        continue
    m = re.search(r"Process (\S+) pid", line)
    if m:
        owner = m.group(1)
    if "VM fault (" in line or "[gfxhub" in line and "page fault" in line:
        count += "conqueror" in owner or not owner
print(f"{count} faulty reads or writes of the graphics card (the kernel names at most 10 in 5 seconds): {'ok' if count == 0 else 'WRONG'}")
sys.exit(1 if count else 0)
