#!/usr/bin/env python3
"""Runs the player (conquerorsruntime, the program inside every built game) with a small game on this machine and measures its picture: the same game as
web_player.py (smoke in front of a cube, water over cubes), made without the editor. For the platforms whose player was only compiled before.

  python3 Tools/Tests/player_run.py --runtime <conquerorsruntime> [--out <folder>] [--seconds N] [--renderer NAME] [--expect NAME] [-- <wrapper ...>]

The words after -- are put in front of the player: xvfb-run -a, qemu-riscv64-static -L <sysroot>, ...
Passes when the game starts, both checks see what they should, the player closes by itself with exit code 0 and its log has no shader or graphics error.
--expect: the graphics API the log must name (OpenGL, Vulkan, Metal, Direct3D 11 ...). The picture and the log are left in --out."""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import web_player

BAD = re.compile(r"link error|compile error|\[error\]|CRITICAL|GL_INVALID|INVALID_OPERATION|VUID-|rejected by the driver|error X\d{4}", re.I)
NOT_OURS = re.compile(r"^\W*(libmutter|mutter|Gdk|Gtk|GLib|dconf|weston)\b|\b(libmutter|mutter)-(CRITICAL|WARNING)", re.I)   # messages of the test's own screen


def main():
    args = sys.argv[1:]
    wrap = []
    if "--" in args:
        wrap = args[args.index("--") + 1:]
        args = args[:args.index("--")]
    ap = argparse.ArgumentParser(description="Run the player with a small game and measure its picture")
    ap.add_argument("--runtime", required=True)
    ap.add_argument("--out", default="player-test")
    ap.add_argument("--seconds", type=float, default=300, help="time limit for the whole run")
    ap.add_argument("--renderer", help="CQ_RENDERER for the player")
    ap.add_argument("--expect", help="the graphics API the log must name")
    ap.add_argument("--hdr-off", action="store_true", help="the scene with Post Processing > HDR off")
    ap.add_argument("--allow", action="append", default=[], help="a log line with this text is not an error (repeatable)")
    a = ap.parse_args(args)

    out = Path(a.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    runtime = Path(a.runtime).resolve()
    work = Path(tempfile.mkdtemp(prefix="cq-player-"))
    try:
        game = web_player.make_game(work / "game", not a.hdr_off)
        picture = out / "player.png"
        script = work / "player.txt"
        script.write_text(f"timeout {int(a.seconds)}\nwait_until {int(a.seconds * 800)} game mode project\nwait 60\n"
                          f'screenshot "{picture.as_posix()}"\nwait 5\nquit\n', encoding="utf-8")
        env = dict(os.environ, CQ_AUTOMATION=str(script), CQ_AUDIO_NULL="1")
        if a.renderer:
            env["CQ_RENDERER"] = a.renderer
        started = time.time()
        before = {(f.stat().st_ino, f.stat().st_mtime) for f in runtime.parent.glob("Conqueror*.log")}   # an editor that ended just now wrote here too
        with open(out / "output.txt", "wb") as log:
            try:
                code = subprocess.run([*wrap, str(runtime), str(game)], cwd=str(game), env=env, stdout=log, stderr=subprocess.STDOUT, timeout=a.seconds + 60).returncode
            except subprocess.TimeoutExpired:
                code = "no end after %d s" % (a.seconds + 60)
        seconds = time.time() - started
        result = Path(str(script) + ".result.txt")
        result = result.read_text(encoding="utf-8", errors="replace") if result.is_file() else ""
        text = (out / "output.txt").read_text(encoding="utf-8", errors="replace")
        for log in [*game.rglob("*.log"), *(f for f in runtime.parent.glob("Conqueror*.log") if (f.stat().st_ino, f.stat().st_mtime) not in before)]:
            shutil.copy(log, out / log.name)
            text += "\n" + log.read_text(encoding="utf-8", errors="replace")
        problems = []
        if code != 0:
            problems.append(f"exit code {code}")
        if "DONE failures=0" not in result:
            problems.append("the automation did not finish: " + " / ".join(result.splitlines()[-4:]))
        if picture.is_file():
            right, lines = web_player.check_picture(picture, not a.hdr_off)
            print("\n".join(lines))
            if not right:
                problems.append("the picture is wrong")
        else:
            problems.append("no picture")
        for line in list(dict.fromkeys(re.sub(r"^\[?[\d:. -]+\]?", "", l) for l in text.splitlines() if BAD.search(l) and not NOT_OURS.search(l) and not any(w in l for w in a.allow)))[:20]:
            problems.append("log: " + line[:300])
        # What the engine wrote when it crashed: the reason and the call stack
        for home in {game, Path.home(), *(Path(os.environ[v]) for v in ("LOCALAPPDATA", "APPDATA") if os.environ.get(v))}:
            for report in [*home.glob("crash_dumps/*"), *home.glob("*/crash_dumps/*"), *home.glob("*/*/crash_dumps/*"), *home.glob(".*/*/*/crash_dumps/*")]:
                if report.is_file() and report.stat().st_mtime >= started - 2:
                    shutil.copy(report, out / report.name)
                    if report.suffix == ".txt":
                        print(report.read_text(encoding="utf-8", errors="replace"))
        backend = re.findall(r"Graphics backend: (.+)", text)
        print("graphics:", backend[-1] if backend else "not in the log", "/", " ".join(re.findall(r"Device: .+", text)[-1:]))
        if a.expect and not (backend and a.expect.lower() in backend[-1].lower()):
            problems.append(f"{a.expect} was expected")
        for p in problems:
            print("problem:", p)
        if problems:
            print("\n".join(text.splitlines()[-40:]))
        print(f"{'FAIL' if problems else 'PASS'} player, {seconds:.0f} s")
        return 1 if problems else 0
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
