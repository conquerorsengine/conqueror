#!/usr/bin/env python3
"""A game test in the iOS Simulator (CI): installs the app, launches it, waits, takes a screenshot and checks that the scene is drawn
(not black / a single colour, the app is still running). On failure it writes the app's last log lines.

  python3 Tools/iOS/simulator_test.py <MyGame.app> --screenshot shot.png [--wait 40] [--expect-log REGEX]

--expect-log: the game's own log (stdout / stderr of the app) must contain a line matching REGEX (e.g. the ARKit state).
"""

import argparse
import json
import plistlib
import re
import struct
import subprocess
import sys
import time
import zlib
from pathlib import Path


def log(msg):
    print(f"[simulator_test] {msg}", flush=True)


def sh(cmd, check=True):
    log("$ " + " ".join(str(c) for c in cmd))
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if check and r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        sys.exit(f"command failed: {cmd[:3]}")
    return r


def machine_state(when, processes=12):
    """The Mac's free memory, swap, load and its largest / busiest processes: a Mac without free memory stops the simulator's Metal server
    for seconds, and the frames it was drawing are cancelled with a timeout (command buffer error 2)."""
    out = lambda *cmd: subprocess.run(cmd, capture_output=True, text=True).stdout
    pages = dict(re.findall(r"^(.+?):\s+(\d+)\.", out("vm_stat"), re.M))
    size = int(out("sysctl", "-n", "hw.pagesize") or 16384)
    mb = lambda name: int(pages.get(name, 0)) * size >> 20
    log(f"Machine {when}: free {mb('Pages free')} MB, inactive {mb('Pages inactive')} MB, compressed {mb('Pages occupied by compressor')} MB of "
        f"{int(out('sysctl', '-n', 'hw.memsize') or 0) >> 20} MB, swap {out('sysctl', '-n', 'vm.swapusage').strip()}, load {out('sysctl', '-n', 'vm.loadavg').strip()}")
    rows = [l.split(None, 4) for l in out("ps", "-axo", "pid=,rss=,%cpu=,etime=,comm=").splitlines()]
    rows = [r for r in rows if len(r) == 5]
    largest = sorted(rows, key=lambda r: -int(r[1]))[:processes]
    busiest = [r for r in sorted(rows, key=lambda r: -float(r[2]))[:5] if r not in largest]
    for pid, rss, cpu, age, name in largest + busiest:
        log(f"  {int(rss) >> 10:6} MB {cpu:>6} % {age:>12} {pid:>6} {Path(name).name}")


def wait_until_quiet(limit=600.0, idle=60.0, paged=8.0, samples=3):
    """Waits for the end of the simulator's own start. After "booted" it goes on for minutes with its home screen, widgets, wallpapers and Spotlight: a CI
    Mac (3 processors, 7 GB) had a load of 275 to 510 when the game was launched into that. The simulator's Metal server then stands still for 10 to 50 s,
    the frames being drawn are cancelled with a timeout and the picture stays black. Quiet: the processors are idle and nothing is read from or
    written to the swap file, three times in a row."""
    started, quiet, busy = time.time(), 0, "?"
    swapped = None
    while time.time() - started < limit:
        # The first sample of top is the average since the start of the Mac
        usage = re.findall(r"CPU usage:.*?([\d.]+)% idle", subprocess.run(["top", "-l", "2", "-n", "0", "-s", "5"], capture_output=True, text=True).stdout)
        pages = [int(n) for n in re.findall(r"^Swap(?:ins|outs):\s+(\d+)", subprocess.run(["vm_stat"], capture_output=True, text=True).stdout, re.M)]
        before, swapped = swapped, sum(pages)
        megabytes = 0.0 if before is None else (swapped - before) * 16384 / 2 ** 20
        busy = f"{usage[-1] if usage else '?'} % idle, {megabytes:.0f} MB swapped"
        quiet = quiet + 1 if usage and float(usage[-1]) >= idle and megabytes <= paged else 0
        if quiet >= samples:
            log(f"The Mac is quiet after {time.time() - started:.0f} s ({busy})")
            return
    log(f"The Mac is still busy after {limit:.0f} s ({busy}): the game is launched anyway")


def png_stats(path: Path):
    """An 8-bit RGB / RGBA PNG: the mean and standard deviation (brightness), every 4th row / column."""
    data = path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "not a PNG"
    pos, idat, width, height, bpp = 8, b"", 0, 0, 4
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            width, height, depth, color = struct.unpack(">IIBB", body[:10])
            assert depth == 8 and color in (2, 6), f"unsupported PNG (depth {depth}, color {color})"
            bpp = 3 if color == 2 else 4
        elif kind == b"IDAT":
            idat += body
        pos += 12 + length
    raw = zlib.decompress(idat)
    stride = width * bpp
    prev = bytearray(stride)
    total = total2 = count = 0
    for y in range(height):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        if f == 1:
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 255
        elif f == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 255
        elif f == 3:
            for i in range(stride):
                left = line[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + ((left + prev[i]) >> 1)) & 255
        elif f == 4:
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        if y % 4 == 0:
            for x in range(0, width, 4):
                o = x * bpp
                lum = 0.2126 * line[o] + 0.7152 * line[o + 1] + 0.0722 * line[o + 2]
                total += lum
                total2 += lum * lum
                count += 1
        prev = line
    mean = total / max(count, 1)
    return width, height, mean, max(0.0, total2 / max(count, 1) - mean * mean) ** 0.5


def boot(udid):
    # After the simulator's Metal host had crashed, the restarted simulator once never finished booting and the wait took the CI step's whole 90
    # minutes (CI 51711195257): the wait ends after 7 minutes, the simulator service is restarted and it is tried once more
    for last in (False, True):
        sh(["xcrun", "simctl", "boot", udid], check=False)
        cmd = ["xcrun", "simctl", "bootstatus", udid, "-b"]
        log("$ " + " ".join(cmd))
        try:
            if subprocess.run(cmd, capture_output=True, text=True, timeout=420).returncode == 0:
                return
            log("bootstatus failed")
        except subprocess.TimeoutExpired:
            log("the simulator did not finish booting in 7 minutes")
        if last:
            sys.exit("the iOS Simulator does not boot")
        sh(["xcrun", "simctl", "shutdown", udid], check=False)
        sh(["killall", "-9", "com.apple.CoreSimulator.CoreSimulatorService"], check=False)
        time.sleep(5)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("app", type=Path)
    ap.add_argument("--screenshot", type=Path, required=True)
    ap.add_argument("--wait", type=float, default=40.0)
    ap.add_argument("--expect-log", default=None)
    ap.add_argument("--close", action="append", default=[],
                    help="bundle id of an app to terminate before the launch (e.g. the game an earlier step left running)")
    args = ap.parse_args()

    bundle_id = plistlib.load(open(args.app / "Info.plist", "rb"))["CFBundleIdentifier"]
    devices = json.loads(sh(["xcrun", "simctl", "list", "devices", "available", "-j"]).stdout)["devices"]
    phones = [d for runtime, ds in devices.items() if "iOS" in runtime for d in ds if "iPhone" in d.get("name", "")]
    if not phones:
        sys.exit("no iPhone simulator available")
    device = phones[-1]
    udid = device["udid"]
    log(f"Simulator: {device['name']} ({udid})")
    boot(udid)
    sh(["xcrun", "simctl", "install", udid, args.app])
    # The game left by the previous step is closed: the test game uses the simulator's GPU server (SimMetalHost) alone
    for other in args.close:
        if other != bundle_id:
            sh(["xcrun", "simctl", "terminate", udid, other], check=False)
    # The simulator starts the app on its own side: a relative path is resolved there, and when it could not open SpringBoard
    # refused to launch
    out_log = Path(args.screenshot).resolve().with_suffix(".log")

    def attempt():
        launch = ["xcrun", "simctl", "launch"]
        if args.expect_log:
            launch += [f"--stdout={out_log}", f"--stderr={out_log}"]
        wait_until_quiet()
        machine_state("before the launch")
        launched = sh(launch + [udid, bundle_id])
        pid = launched.stdout.strip().split(":")[-1].strip()
        log(f"Started {bundle_id} (pid {pid}), waiting {args.wait:.0f} s")
        time.sleep(args.wait)
        sh(["xcrun", "simctl", "io", udid, "screenshot", args.screenshot])
        machine_state("with the game")
        running = sh(["xcrun", "simctl", "spawn", udid, "launchctl", "list"], check=False).stdout
        alive = bundle_id in running
        width, height, mean, std = png_stats(args.screenshot)
        log(f"Screenshot {width}x{height}: mean {mean:.1f}, std {std:.1f}, app running: {alive}")
        ok = alive and mean > 8.0 and std > 3.0
        if args.expect_log:
            text = out_log.read_text(errors="replace") if out_log.exists() else ""
            # The engine's own log files too (in the app's data container)
            container = sh(["xcrun", "simctl", "get_app_container", udid, bundle_id, "data"], check=False).stdout.strip()
            if container and Path(container).is_dir():
                for f in sorted(Path(container).rglob("*.log"))[:20]:
                    text += "\n" + f.read_text(errors="replace")
            hits = [l for l in text.splitlines() if re.search(args.expect_log, l)]
            log(f"Game log: {len(text.splitlines())} lines, {len(hits)} matching {args.expect_log!r}")
            for l in hits[:5]:
                log("  " + l.strip())
            if not hits:
                print("\n".join(text.splitlines()[-80:]))
                ok = False
        logs = "" if ok else sh(["xcrun", "simctl", "spawn", udid, "log", "show", "--last", "3m", "--style", "compact", "--predicate",
                                 'process == "conqueror"'], check=False).stdout
        return ok, alive, logs

    ok, alive, logs = attempt()
    # The iOS Simulator's Metal server (SimMetalHost) occasionally crashes and restarts (command buffer error 2 / 4, "XPC service was
    # lost"); the game closes at that moment. This is the simulator's own fault (the same rate before and after a42424d6: CI diagnosis
    # runs 4-6): it is retried once and reported as a warning. A command buffer cancelled by a timeout (error 2) is the same server
    # problem: the game stays open but the frame stays black (CI 45113494501: the same commit passed on the next run)
    host_lost = "XPC service was lost" in logs or "MTLCommandBufferErrorDomain error 4" in logs or "MTLCommandBufferErrorDomain error 2" in logs
    if not ok and host_lost:
        print("::warning title=iOS Simulator::the simulator's Metal host (SimMetalHost) restarted during the run; the game is launched once more")
        sh(["xcrun", "simctl", "terminate", udid, bundle_id], check=False)
        # The simulator starts afresh: once its own home screen had gone down together with the Metal host, and the second launch was refused ("The
        # system shell probably crashed", CI 51656032270)
        sh(["xcrun", "simctl", "shutdown", udid], check=False)
        boot(udid)
        ok, alive, logs = attempt()
    if not ok:
        print("\n".join(logs.splitlines()[-120:]))
        crash_dir = Path.home() / "Library" / "Logs" / "DiagnosticReports"
        for report in sorted(crash_dir.glob("conqueror*"))[-1:]:
            print(report.read_text(errors="replace")[:6000])
        sys.exit("the game did not render on the iOS Simulator" if alive else "the game is not running on the iOS Simulator")
    log("OK: the game runs and renders on the iOS Simulator")


if __name__ == "__main__":
    main()
