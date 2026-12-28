"""Starts the player (conquerorsruntime, the program inside every built game) with an automation file: in a compositor of its own on Linux and the BSDs, in a
normal window on Windows and the Mac. Used by the checks that open a game with it."""
import os
import shutil
import subprocess
import sys
import tempfile


def play(bin_dir, game, text, seconds):
    # Returns the result lines and the program's own output
    work = tempfile.mkdtemp(prefix="cqplayer_test_")
    script = os.path.join(work, "player.txt")
    with open(script, "w", encoding="utf-8") as f:
        f.write(text.replace("{work}", os.environ.get("CQ_PLAYER_PICTURES", work)))
    seconds *= max(1.0, float(os.environ.get("CQ_AUTOMATION_SLOWER", "1")))
    env = dict(os.environ, CQ_AUTOMATION=script, CQ_AUDIO_NULL="1", XDG_CACHE_HOME=os.path.join(work, "cache"))
    desktop = sys.platform in ("win32", "darwin")
    cmd = [os.path.join(bin_dir, "conquerorsruntime" + (".exe" if sys.platform == "win32" else "")), game]
    if not desktop and shutil.which("mutter"):
        bus = ["--config-file=" + env["CQ_DBUS_CONF"]] if env.get("CQ_DBUS_CONF") else []
        cmd = ["timeout", str(int(seconds) + 10), "dbus-run-session", *bus, "--", "mutter", "--headless", "--virtual-monitor", "1280x720",
               "--wayland-display", f"cqplayer-{os.getpid()}", "--", "timeout", str(int(seconds)), *cmd]
    try:
        p = subprocess.run(cmd, cwd=bin_dir, env=env, capture_output=True, text=True, errors="replace", timeout=seconds + 30)
        output = p.stdout + p.stderr
    except subprocess.TimeoutExpired as e:
        output = "".join(x.decode(errors="replace") if isinstance(x, bytes) else x or "" for x in (e.stdout, e.stderr)) + "\nthe player did not end"
    result = open(script + ".result.txt", encoding="utf-8", errors="replace").read() if os.path.exists(script + ".result.txt") else ""
    shutil.rmtree(work, ignore_errors=True)
    return result, output


def check(bin_dir, game, text, seconds):
    result, output = play(bin_dir, game, text, seconds)
    print("\n".join(l for l in result.splitlines() if "GAME " in l or "FAIL" in l or "DONE" in l))
    if "DONE failures=0" not in result:
        print(output[-1500:])
        sys.exit(1)
