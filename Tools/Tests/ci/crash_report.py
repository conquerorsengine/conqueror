#!/usr/bin/env python3
"""The report a crashed program leaves: every way to crash has to end the program, name the reason, list the callers inside the engine and put the same text
into the log; on Windows the minidump may not be empty. A report without that says nothing about a crash on a computer we do not have.

usage: crash_report.py <bin folder> <output folder> [-- <wrapper ...>]
The words after -- are put in front of the player (xvfb-run -a ...)."""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import web_player

# way to crash -> what the report has to say on Windows, elsewhere, and how many callers inside the engine at least (the exception leaves a thread of its own)
KINDS = {"segv": ("ACCESS_VIOLATION", "SIGSEGV", 5), "abort": ("abort", "SIGABRT", 5), "throw": ("abort|C\\+\\+ exception|test exception", "test exception", 2)}


def new_reports(game, since):
    # In the project's folder; before a project is open, or for a built game, in the application data: <company>/<game>/crash_dumps
    roots = [game, os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share", Path.home() / "Library/Application Support", os.environ.get("APPDATA")]
    files = [f for r in roots if r for d in ("crash_dumps/*", "*/crash_dumps/*", "*/*/crash_dumps/*") for f in Path(r).glob(d)]
    return [f for f in files if f.is_file() and f.stat().st_mtime >= since]


def main():
    args, wrap = sys.argv[1:], []
    if "--" in args:
        wrap = args[args.index("--") + 1:]
        args = args[:args.index("--")]
    bin_dir, out = Path(args[0]).resolve(), Path(args[1]).resolve()
    windows = sys.platform == "win32"
    player = bin_dir / ("conquerorsruntime.exe" if windows else "conquerorsruntime")
    failed = 0
    for kind, reason in KINDS.items():
        work = Path(tempfile.mkdtemp(prefix="cq-crash-"))
        game = web_player.make_game(work / "game")
        script = work / "crash.txt"
        script.write_text(f"timeout 200\nwait_until 200000 game mode project\nwait 5\ncrash_test {kind}\n", encoding="utf-8")
        env = dict(os.environ, CQ_AUTOMATION=str(script), CQ_AUDIO_NULL="1")
        since = time.time() - 1
        before = {(f.stat().st_ino, f.stat().st_mtime) for f in bin_dir.glob("Conqueror*.log")}
        try:
            p = subprocess.run([*wrap, str(player), str(game)], cwd=str(game), env=env, capture_output=True, text=True, errors="replace", timeout=300)
            code, output = p.returncode, p.stdout + p.stderr
        except subprocess.TimeoutExpired:
            code, output = "no end after 300 s", ""
        reports = new_reports(game, since)
        texts = [f for f in reports if f.suffix == ".txt"]
        report = texts[0].read_text(encoding="utf-8", errors="replace") if texts else ""
        logs = [*game.rglob("Conqueror*.log"), *(f for f in bin_dir.glob("Conqueror*.log") if (f.stat().st_ino, f.stat().st_mtime) not in before)]
        log = "\n".join(f.read_text(encoding="utf-8", errors="replace") for f in logs)
        stack = report[report.find("Call stack"):]
        frames = len(re.findall(r"conquerorsruntime|libEngine", stack))
        problems = []
        if code == 0 or isinstance(code, str):
            problems.append(f"exit code {code}")
        if not re.search(reason[0 if windows else 1], report):
            problems.append("the reason is not in the report")
        if frames < reason[2]:
            problems.append(f"only {frames} callers inside the engine")
        if "Triggering test crash" not in log:
            problems.append("the last lines of the log are missing")
        if windows and "The program crashed" not in log:
            problems.append("the report is not in the log")
        dumps = [f.stat().st_size for f in reports if f.suffix == ".dmp"]
        if windows and not (dumps and dumps[0] > 10000):
            problems.append(f"minidump: {dumps} bytes")
        print(f"{'FAIL' if problems else 'PASS'} {kind}: exit code {code}, {frames} callers" + (f", minidump {dumps[0] >> 10} KB" if dumps else "") + "".join("\n  " + p for p in problems))
        if problems:
            failed = 1
            print(report[:4000] or "no report\n" + output[-3000:])
        (out / kind).mkdir(parents=True, exist_ok=True)
        for f in [*reports, *logs]:
            shutil.copy(f, out / kind / f.name)
        shutil.rmtree(work, ignore_errors=True)
    return failed


if __name__ == "__main__":
    sys.exit(main())
