#!/usr/bin/env python3
"""Opens a test's project with the player (conquerorsruntime, the program inside every built game) headless and plays an automation file there.

usage: run_player_script.py <bin folder> <project folder> <automation file>
"""
import os
import subprocess
import sys
import tempfile

bin_dir, project = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
source = sys.argv[3]
work = tempfile.mkdtemp(prefix="cqplayer_test_")
script = os.path.join(work, "player.txt")
with open(source) as f, open(script, "w") as g:
    g.write(f.read().replace("{work}", os.environ.get("CQ_PLAYER_PICTURES", work)))
env = dict(os.environ, CQ_AUTOMATION=script, CQ_AUDIO_NULL="1", XDG_CACHE_HOME=os.path.join(work, "cache"))
name = f"cqplayer-{os.getpid()}"
bus = ["--config-file=" + env["CQ_DBUS_CONF"]] if env.get("CQ_DBUS_CONF") else []
cmd = ["timeout", "100", "dbus-run-session", *bus, "--", "mutter", "--headless", "--virtual-monitor", "1280x720", "--wayland-display", name, "--",
       "sh", "-c", f'timeout 90 "{bin_dir}/conquerorsruntime" "{project}"; echo PLAYER_EXIT=$?']
p = subprocess.run(cmd, cwd=bin_dir, env=env, capture_output=True, text=True)
result = open(script + ".result.txt").read() if os.path.exists(script + ".result.txt") else ""
print("\n".join(l for l in result.splitlines() if "GAME " in l or "FAIL" in l or "DONE" in l))
if "DONE failures=0" not in result:
    print((p.stdout + p.stderr)[-1500:])
    sys.exit(1)
