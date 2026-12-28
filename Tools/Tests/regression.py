#!/usr/bin/env python3
"""Engine regression tests: hub templates and targeted feature checks, run through the editor's automation.

usage: regression.py [--list] [-j N] [--shard I/N] [--minutes N] [--retry N] [--known <file>] [--report <folder>] [case ...]
  (no cases = everything; -j N runs N editors at the same time)
  --shard I/N      only the I-th of N parts of the cases (I = 1..N): several machines share the suite (GitHub, tests.yml)
  --minutes N      no case starts after N minutes (without -j); the summary names the cases that did not run
  --retry N        a failed case runs up to N more times; it passes when one of them does and is listed as unsteady
  --known <file>   "<case> <reason>" per line (a * at the end of the name matches the rest): these cases cannot pass on this kind of machine (no
                   graphics card ...). They still run and are listed, but do not fail the suite; one that passes is named, so the list stays true
  --clean          the project of a case is deleted when the case is over (a whole suite needs more room than a rented machine has)
  --report <dir>   results.json, the summary as Markdown and, for every failed case, its result file, the editor's log and the last picture

Cases:
  template:<id>   generated for every hub template: the hub creates a fresh project, the editor opens it, presses Play
                  for 240 frames and stops. Passes with 0 script errors.
  sample:<name>   generated for every project in Samples/: a fresh copy is opened and every scene is played for 90
                  frames. Passes with 0 script errors in every scene (the UI widgets are created, scripts find them).
  <name>          Tools/Tests/cases/<name>.txt: an editor automation script. Header lines:
                      # template: <hub template id>   the project the case runs on (made fresh with the hub)
                      # serial                         timing-sensitive: runs alone after the parallel cases (-j)
                      # requires: VAR                  runs only when environment variable VAR is set (else SKIP)
                      # env: K=V K2=V2                 extra environment for the editor of this case
                      # renderer: <name>               the case is about this graphics API (CQ_TEST_RENDERERS below)
                      # matrix: VAR=v1 v2 ...          runs the case once per value as <name>@<value> with VAR=<value>;
                                                       "{matrix}" in the script is replaced by the value
                      # hub                            the script runs in the hub (conquerorslauncher) with its own fresh
                                                       config folder instead of in the editor (no project is made)
                      # setup: <command>               runs before the case (e.g. a fixture generator from cases/assets)
                      # teardown: <command>            runs after the case, also when it failed ("{bin}": the binaries)
                      # check: <command>               runs after a passing case; a non-zero exit fails the case
                                                       (e.g. start the built game with the player)
                  "{dir}" in the script is replaced by Tools/Tests/cases (checks/*.cqs live there), "{work}" by the
                  regression work folder. A check script
                  creates an entity named RegressionCheckOK when its condition holds; the case then expects it.

Every case must end with "DONE failures=0" and the editor must exit with code 0 (a crash while shutting down, e.g. a
GPU resource released after the GL context, is a failure too).

Environment (headless machines need a compositor, see Docs/Testing.md):
  CQ_RUNNER      wrapper "<automation file> <project dir>" that runs the editor and prints ENGINE_EXIT=<code>
  CQ_HUB_RUNNER  wrapper "<automation file>" that runs the hub (conquerorslauncher)
  CQ_TEST_RENDERERS  the graphics APIs this machine has a driver for ("d3d11 d3d12"): a case with "# matrix: CQ_RENDERER=..." runs with these
                 instead, a case about another API is skipped. Without it every case runs with the APIs it names
Projects are made in ~/.cache/cq-build/regression. Game saves go to XDG_DATA_HOME (set it to keep tests away from
your own saves).
"""
import glob
import json
import os
import platform
import re
import shlex
import shutil
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor, as_completed

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
# CQ_REGRESSION_BIN: a copy of build/bin (so a rebuild does not break the results while the regression runs in
# the background)
BIN = os.environ.get("CQ_REGRESSION_BIN") or os.path.join(ROOT, "build", "bin")
# So the tests do not play sound on the speakers: the engine uses miniaudio's silent null device (the clock still advances
# in real time)
os.environ.setdefault("CQ_AUDIO_NULL", "1")
# Many tests measure a fixed place of the picture: the side panels keep the widths of 0.59.15 (the toolbar needs 1530 pixels) when the toolbar changes.
# A test of the real default layout has "# env: CQ_TOOLBAR_WIDTH=0"
os.environ.setdefault("CQ_TOOLBAR_WIDTH", "1530")
CASES = os.path.join(HERE, "cases")
# CQ_REGRESSION_WORK: another work folder (two runs on different builds at the same time do not share the cases' projects and recordings)
WORK = os.environ.get("CQ_REGRESSION_WORK") or os.path.join(os.path.expanduser("~"), ".cache", "cq-build", "regression")


def slashes(path):
    # Windows: a backslash in a header command or an automation line is an escape character
    return path.replace("\\", "/")


def command(line):
    # A command of a case header; "python3" is the Python running the tests (Windows has no program with that name)
    parts = shlex.split(line)
    if parts and parts[0] == "python3":
        return [sys.executable] + parts[1:]
    return [bash_exe(), "-c", line] if any(p in (">", ">>", "|", "&&", ";") for p in parts) else parts


def host_platform():
    # The name the engine gives this system (BuildPipeline::HostPlatform)
    if os.name == "nt":
        return "Windows ARM64" if platform.machine().upper() == "ARM64" else "Windows"
    return {"darwin": "macOS"}.get(sys.platform, "Linux")


def hub_templates():
    # Hub template IDs: the { "id", "Name", "Category", ... } rows in the Launcher/src/HubTemplates.cpp list
    src = open(os.path.join(ROOT, "Launcher", "src", "HubTemplates.cpp"), encoding="utf-8").read()
    body = src[src.index("GetTemplates()"):]
    return re.findall(r'\{\s*"([a-z0-9]+)",\s*"[^"]+",\s*"(?:Core|Sample|Test)"', body)


def exe(*names):
    # The new lower-case name (conquerorsengine ...); the earlier names (ConquerorsEngine, ConquerorEngine) in old build folders
    for n in names:
        for suffix in ("", ".exe"):
            p = os.path.join(BIN, n + suffix)
            if os.path.exists(p):
                return p
    return os.path.join(BIN, names[0])


def cdb_path():
    # The debugger of the Windows SDK for this computer's own processor
    import glob
    for kind in (["arm64"] if platform.machine().upper() == "ARM64" else []) + ["x64"]:
        for found in glob.glob(rf"C:\Program Files*\Windows Kits\10\Debuggers\{kind}\cdb.exe"):
            return found
    return None


def process_tree(pid):
    # [(pid, command line)] of the process and everything it started
    try:
        if os.name == "nt":
            out = subprocess.run(["powershell", "-NoProfile", "-Command",
                                  "Get-CimInstance Win32_Process | ForEach-Object { \"$($_.ProcessId) $($_.ParentProcessId) $($_.Name) $($_.CommandLine)\" }"],
                                 capture_output=True, text=True, errors="replace", timeout=60).stdout
        else:
            out = subprocess.run(["ps", "-axww", "-o", "pid=,ppid=,args="], capture_output=True, text=True, errors="replace", timeout=60).stdout
    except (OSError, subprocess.TimeoutExpired):
        return [(pid, "?")]
    rows = [(int(f[0]), int(f[1]), f[2]) for f in (l.split(None, 2) for l in out.splitlines()) if len(f) == 3 and f[0].isdigit() and f[1].isdigit()]
    tree, todo = [], [pid]
    while todo:
        parent = todo.pop(0)
        tree += [(p, text) for p, _, text in rows if p == parent and p not in {t[0] for t in tree}]
        todo += [p for p, pp, _ in rows if pp == parent and p != parent and p not in {t[0] for t in tree}]
    return tree or [(pid, "?")]


def hang_report(tree):
    # What a program that no longer goes on is doing: every process it started and, for the engine's own, the call stack of every thread
    lines = ["--- the processes at the time limit:"] + [f"  {p}  {text[:300]}" for p, text in tree]
    for pid, text in tree:
        if not re.search(r"conquerors(engine|launcher|runtime)", text, re.I) or re.match(r"\S*(bash|sh|timeout|mutter|dbus-run-session)\s", text):
            continue
        if os.name == "nt":
            cdb = cdb_path()
            cmd = [cdb, "-pv", "-p", str(pid), "-y", BIN, "-c", ".lines -e; ~*kn 40; qd"] if cdb else None
        elif sys.platform == "darwin":
            cmd = ["sample", str(pid), "2", "-mayDie"]
        else:
            cmd = ["gdb", "-p", str(pid), "-batch", "-nx", "-ex", "set pagination off", "-ex", "thread apply all bt 30"] if shutil.which("gdb") else None
        if not cmd:
            continue
        try:
            out = subprocess.run(cmd, capture_output=True, text=True, errors="replace", timeout=240, check=False).stdout or ""
        except (OSError, subprocess.TimeoutExpired) as e:
            out = f"({e})"
        keep = [l for l in out.splitlines() if l.strip() and not l.startswith(("ModLoad", "[New LWP", "warning:"))]
        lines += [f"--- the threads of {pid}:"] + keep[:400]
    return "\n".join(lines)


def end_tree(tree):
    # Also what the program started: a child that goes on holds the files the next case needs
    for pid, _ in reversed(tree):
        try:
            if os.name == "nt":
                subprocess.run(["taskkill", "/F", "/T", "/PID", str(pid)], capture_output=True, timeout=60, check=False)
            else:
                os.kill(pid, 9)
        except (OSError, subprocess.TimeoutExpired):
            pass


def run(cmd, env=None, cwd=None):
    # In a parallel run (-j) every worker's environment (its own game save folder) comes from
    # run_case
    # CQ_PROCESS_TIMEOUT (seconds, default none): a hung program is ended so one case cannot stop the whole run (CI), after a report of what it was
    # doing
    limit = float(os.environ.get("CQ_PROCESS_TIMEOUT", "0")) or None
    p = subprocess.Popen(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors="replace")
    try:
        out, err = p.communicate(timeout=limit)
        return p.returncode, (out or "") + (err or "")
    except subprocess.TimeoutExpired:
        tree = process_tree(p.pid)
        report = hang_report(tree)
        end_tree(tree)
        p.kill()
        try:
            out, err = p.communicate(timeout=30)
        except subprocess.TimeoutExpired:
            out, err = "", ""
        return 124, (out or "") + (err or "") + "\nPROCESS TIMEOUT after %ss\n" % limit + report


def samples():
    # The sample projects with Samples/<Name>/<Name>.cqproj (Parkour, Ember Trail, Tetris)
    base = os.path.join(ROOT, "Samples")
    if not os.path.isdir(base):
        return []
    return sorted(d for d in os.listdir(base) if os.path.isfile(os.path.join(base, d, d + ".cqproj")))


def sample_project(sample, name):
    # A fresh copy of the sample (the files in the repository and the copy the user opened are not
    # touched)
    os.makedirs(WORK, exist_ok=True)
    project = os.path.join(WORK, name)
    if os.path.isdir(project) and os.path.basename(project).startswith("Reg_sample_"):
        shutil.rmtree(project)
    shutil.copytree(os.path.join(ROOT, "Samples", sample), project)
    return project


def sample_script(project):
    lines = ["wait 40"]
    for scene in sorted(f[:-8] for f in os.listdir(os.path.join(project, "Assets", "Scenes")) if f.endswith(".cqscene")):
        lines += [f"open_scene Assets/Scenes/{scene}.cqscene", "wait 20", "focus Game", "script_errors mark", "play", "wait 90",
                  "script_errors expect 0", "stop", "wait 10"]
    return "\n".join(lines + ["quit"]) + "\n"


def make_project(tid, name, env=None):
    os.makedirs(WORK, exist_ok=True)
    project = os.path.join(WORK, name)
    if os.path.isdir(project):
        shutil.rmtree(project)
    script = os.path.join(WORK, f"_hub_{name}.txt")
    with open(script, "w") as f:
        f.write(f'wait 20\nhub create {tid} {name} "{WORK}"\nwait 5\nquit\n')
    # The tests' Hub uses its own settings folder: test projects are not added to the user's project list (hub.yaml)
    env = dict(env or os.environ)
    if "CQ_HUB_CONFIG_DIR" not in env:
        cfg = os.path.join(WORK, "_hubconfig")
        os.makedirs(cfg, exist_ok=True)
        if not os.path.exists(os.path.join(cfg, "hub.yaml")):
            with open(os.path.join(cfg, "hub.yaml"), "w") as f:
                f.write(f'Settings:\n  DefaultLocation: "{WORK}"\nProjects: []\n')
        env["CQ_HUB_CONFIG_DIR"] = cfg
    runner = os.environ.get("CQ_HUB_RUNNER")
    if runner:
        run(["bash", runner, script], env=env)
    else:
        run([exe("conquerorslauncher", "ConquerorsLauncher", "ConquerorLauncher")], env=dict(env or os.environ, CQ_AUTOMATION=script, CQ_AUDIO_NULL="1"), cwd=BIN)
    return project if os.path.isdir(project) else None


# The editor saves its window layout (which tab is in front in each dock) to imgui.ini in the bin folder when it quits, and the next
# editor starts with it: after a Play test the Game tab stayed in front, the next test's Viewport was hidden in its first frames and its
# jitter sequence started at another phase (viewport_dolly_gaps gave 0.773 after another test, 0.832 on its own). Every editor now
# starts with the layout the bin folder had when the run began, and that layout is put back at the end (the user's own layout)
LAYOUT = os.path.join(BIN, "imgui.ini")
LAYOUT_AT_START = open(LAYOUT, "rb").read() if os.path.isfile(LAYOUT) else None


def restore_layout():
    if LAYOUT_AT_START is not None:
        with open(LAYOUT, "wb") as f:
            f.write(LAYOUT_AT_START)
    elif os.path.isfile(LAYOUT):
        try:
            os.remove(LAYOUT)
        except FileNotFoundError:
            pass   # another worker of this run (-j) removed it between the two lines


def bash_exe():
    # On Windows "bash" from a Python process is C:\Windows\System32\bash.exe (WSL: "no installed distributions", the runner never ran:
    # the cdb runs of the Windows probe failed in 1.5 s); the Git for Windows bash runs the runner scripts
    if os.name == "nt":
        for base in (os.environ.get("ProgramFiles"), os.environ.get("ProgramW6432"), r"C:\Program Files"):
            if base and os.path.isfile(os.path.join(base, "Git", "bin", "bash.exe")):
                return os.path.join(base, "Git", "bin", "bash.exe")
    return "bash"


def run_editor(script, project, env=None):
    if os.path.exists(script + ".result.txt"):
        os.remove(script + ".result.txt")
    restore_layout()
    started = time.time() - 1
    runner = os.environ.get("CQ_RUNNER")
    if runner:
        code, out = run([bash_exe(), runner, script, project], env=env)
        m = re.search(r"ENGINE_EXIT=(\d+)", out)
        code = int(m.group(1)) if m else code
    else:
        own = dict(env or os.environ, CQ_AUTOMATION=script, CQ_AUDIO_NULL="1")
        if sys.platform == "darwin":
            # The size the window has on the headless Linux screen: the picture tests look at fixed places, and a Mac's window was 9 pixels higher
            own.setdefault("CQ_WINDOW_SIZE", "1920x1043")
        code, out = run([exe("conquerorsengine", "ConquerorsEngine", "ConquerorEngine"), project], env=own, cwd=BIN)
    result = open(script + ".result.txt", encoding="utf-8", errors="replace").read() if os.path.exists(script + ".result.txt") else ""
    if "DONE failures=" not in result:
        death_report(script, code, out, project, started)
    return code, result


PRINT_LOCK = threading.Lock()


def symbolized_offsets(report):
    cdb = cdb_path()
    if not cdb:
        return ["(no cdb for the report)"]
    text = "\n".join(tail_lines(report, 200))
    offsets = re.findall(r"conquerorsengine\.exe\+0x([0-9a-fA-F]+)", text)
    exe_path = os.path.join(BIN, "conquerorsengine.exe")
    if not offsets or not os.path.isfile(exe_path):
        return []
    cmds = ".lines -e; " + "; ".join(f"ln conquerorsengine+0x{o}" for o in offsets) + "; q"
    try:
        p = subprocess.run([cdb, "-z", exe_path, "-y", BIN, "-c", cmds], capture_output=True, text=True, timeout=600, check=False)
    except (OSError, subprocess.TimeoutExpired) as e:
        return [f"(cdb failed: {e})"]
    keep = [l for l in (p.stdout or "").splitlines() if l.strip() and ("!" in l or "Exact matches" in l or "[" in l) and not l.startswith(("ModLoad", "***"))]
    return [f"--- symbols of {os.path.basename(report)}:"] + keep[-150:]


def symbolized_dump(dump):
    cdb = cdb_path()
    if not cdb:
        return ["(no cdb for the minidump)"]
    try:
        p = subprocess.run([cdb, "-z", dump, "-y", BIN, "-i", BIN, "-c", ".symfix+; .reload /f; .ecxr; kn 40; !analyze -v; q"],
                           capture_output=True, text=True, timeout=600, check=False)
    except (OSError, subprocess.TimeoutExpired) as e:
        return [f"(cdb failed: {e})"]
    keep = [l for l in (p.stdout or "").splitlines() if l.strip() and not l.startswith(("ModLoad", "*** ", "***"))]
    return [f"--- cdb {os.path.basename(dump)}:"] + keep[-120:]


def tail_lines(path, n):
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            return f.read().splitlines()[-n:]
    except OSError:
        return []


def mac_crash_reports(since):
    # What macOS itself writes about a crash (~/Library/Logs/DiagnosticReports): the reason and the crashed thread with function names. It comes a
    # few seconds after the end of the program
    folder = os.path.expanduser("~/Library/Logs/DiagnosticReports")
    lines = []
    for _ in range(10):
        names = [f for f in (os.listdir(folder) if os.path.isdir(folder) else []) if f.lower().startswith("conqueror") and f.endswith(".ips")
                 and os.path.getmtime(os.path.join(folder, f)) >= since]
        if names:
            break
        time.sleep(2)
    for name in sorted(names)[-2:]:
        try:
            with open(os.path.join(folder, name), encoding="utf-8", errors="replace") as f:
                report = json.loads(f.read().split("\n", 1)[1])
            images = report.get("usedImages", [])
            lines += [f"--- macOS: {name}: {json.dumps(report.get('exception', {}))} {json.dumps(report.get('termination', {}))} {json.dumps(report.get('asi', {}))}"[:900]]
            for thread in report.get("threads", []):
                if thread.get("triggered"):
                    for frame in thread.get("frames", [])[:40]:
                        image = images[frame["imageIndex"]].get("name", "?") if frame.get("imageIndex", -1) < len(images) else "?"
                        lines.append(f"  {image}  {frame.get('symbol', '')} + {frame.get('symbolLocation', frame.get('imageOffset', 0))}")
        except (OSError, ValueError, KeyError, IndexError) as e:
            lines.append(f"--- macOS: {name}: cannot be read ({e})")
    return lines


def death_report(script, code, out, project=None, started=0.0):
    # The editor ended before its automation finished (a crash, a kill, a timeout): what is needed to find the cause is printed at once
    # and kept next to the script (<script>.death.txt), before the next case's editor overwrites the logs: the exit code (Windows:
    # 0xC0000005 access violation, 0xC0000374 heap corruption, 0xC0000409 fast fail / stack buffer overrun, 0xC00000FD stack overflow),
    # the start-up trace (Windows, every stage written at once), the end of the editor's log and the crash dumps
    lines = [f"=== the editor ended before its automation finished: {os.path.basename(script)}",
             f"exit code: {code} (0x{code & 0xFFFFFFFF:08X})"]
    if out and out.strip():
        lines += ["--- process output (end):"] + out.strip().splitlines()[-(150 if code != 124 else 500):]
    local = os.environ.get("LOCALAPPDATA")
    if local:
        trace = os.path.join(local, "ConquerorsEngine", "Logs", "ConquerorStartup.log")
        lines += [f"--- {trace}:"] + tail_lines(trace, 40)
    lines += ["--- Conqueror.log (end):"] + tail_lines(os.path.join(BIN, "Conqueror.log"), 40)
    for dumps in ([os.path.join(project, "crash_dumps")] if project else []) + ([os.path.join(local, "ConquerorsEngine", "crash_dumps")] if local else []) + [os.path.join(BIN, "crash_dumps")] + ([os.environ["CQ_SYSTEM_DUMPS"]] if os.environ.get("CQ_SYSTEM_DUMPS") else []):
        if os.path.isdir(dumps):
            found = sorted(os.listdir(dumps), key=lambda f: os.path.getmtime(os.path.join(dumps, f)))[-5:]
            lines += [f"--- {dumps}: " + ", ".join(found)]
            for f in found:
                if f.endswith(".txt"):
                    lines += tail_lines(os.path.join(dumps, f), 40)
                    # Windows: the report's module offsets resolved with the debugger on the executable and its .pdb (the minidump the
                    # crashed process writes for itself can come out empty)
                    if os.name == "nt":
                        lines += symbolized_offsets(os.path.join(dumps, f))
                # Windows: the minidump opened with the debugger and the program's symbols (the build's .pdb next to the executable): the call
                # stack with function names and lines
                if f.endswith(".dmp") and os.name == "nt":
                    lines += symbolized_dump(os.path.join(dumps, f))
    if sys.platform == "darwin" and code not in (0, 124):
        lines += mac_crash_reports(started)
    text = "\n".join(lines) + "\n"
    try:
        with open(script + ".death.txt", "w", encoding="utf-8") as f:
            f.write(text)
    except OSError:
        pass
    with PRINT_LOCK:
        print(text, flush=True)


def run_hub(script, name, env=None):
    # Hub tests: each test with its own empty settings folder (does not touch the user's and the other
    # tests' lists)
    if os.path.exists(script + ".result.txt"):
        os.remove(script + ".result.txt")
    cfg = os.path.join(WORK, f"_hubcfg_{name}")
    if os.path.isdir(cfg) and os.path.basename(cfg).startswith("_hubcfg_"):
        shutil.rmtree(cfg)
    os.makedirs(cfg)
    with open(os.path.join(cfg, "hub.yaml"), "w") as f:
        f.write(f'Settings:\n  DefaultLocation: "{WORK}"\nProjects: []\n')
    env = dict(env or os.environ, CQ_HUB_CONFIG_DIR=cfg)
    runner = os.environ.get("CQ_HUB_RUNNER")
    if runner:
        code, out = run([bash_exe(), runner, script], env=env)
        m = re.search(r"HUB_EXIT=(\d+)", out)
        code = int(m.group(1)) if m else code
    else:
        code, out = run([exe("conquerorslauncher", "ConquerorsLauncher", "ConquerorLauncher")], env=dict(env, CQ_AUTOMATION=script, CQ_AUDIO_NULL="1"), cwd=BIN)
    result = open(script + ".result.txt", encoding="utf-8", errors="replace").read() if os.path.exists(script + ".result.txt") else ""
    return code, result


def case_script(name):
    text = open(os.path.join(CASES, name + ".txt"), encoding="utf-8").read()
    m = re.search(r"^#\s*template:\s*(\S+)", text, re.M)
    return (m.group(1) if m else "empty"), text.replace("{dir}", slashes(CASES)).replace("{work}", slashes(WORK)).replace("{bin}", slashes(BIN)).replace("{platform}", host_platform())


def template_script():
    return "\n".join(["wait 30", "focus Game", "script_errors mark", "play", "wait 240", "script_errors expect 0", "stop", "quit"]) + "\n"


def matrix_of(name):
    # "# matrix: VAR=v1 v2 ..." -> (VAR, [v1, v2, ...]) or None
    path = os.path.join(CASES, name + ".txt")
    if not os.path.exists(path):
        return None
    m = re.search(r"^#\s*matrix:\s*([A-Za-z_][A-Za-z0-9_]*)=(.+)$", open(path, encoding="utf-8").read(), re.M)
    if m and m.group(1) == "CQ_RENDERER" and os.environ.get("CQ_TEST_RENDERERS"):
        return m.group(1), os.environ["CQ_TEST_RENDERERS"].split()
    return (m.group(1), m.group(2).split()) if m else None


def missing_renderer(text):
    # The graphics API a case is about, when this machine has no driver for it (CQ_TEST_RENDERERS)
    here = os.environ.get("CQ_TEST_RENDERERS", "").split()
    wanted = re.findall(r"^#\s*renderer:\s*(\S+)", text, re.M) + re.findall(r"^#\s*env:.*\bCQ_RENDERER=(\S+)", text, re.M)
    if re.search(r"^#\s*(matrix|env):.*\bCQ_GL_PROFILE=", text, re.M):
        wanted.append("opengl")
    return next((w for w in wanted if here and w not in here), None)


def is_serial(case):
    if case.startswith(("template:", "sample:")):
        return False
    path = os.path.join(CASES, case.split("@", 1)[0] + ".txt")
    return os.path.exists(path) and re.search(r"^#\s*serial\b", open(path, encoding="utf-8").read(), re.M) is not None


def run_case(case, env=None):
    result = run_case_inner(case, env)
    if not case.startswith(("template:", "sample:")):
        _, text = case_script(case.partition("@")[0])
        for cmd in re.findall(r"^#\s*teardown:\s*(.+)$", text, re.M):
            run(command(cmd), env=env)
    return result


def run_case_inner(case, env=None):
    start = time.time()
    if case.startswith("sample:"):
        name = "Reg_" + re.sub(r"[^A-Za-z0-9_]", "_", case)
        project = sample_project(case.split(":", 1)[1], name)
        script = os.path.join(WORK, f"_{name}.txt")
        with open(script, "w", encoding="utf-8") as f:
            f.write(sample_script(project))
        code, result = run_editor(script, project, env)
        fails = [l for l in result.splitlines() if " FAIL " in l or l.startswith("FAIL")]
        done = re.search(r"DONE failures=(\d+)", result)
        if not done:
            return False, "automation did not finish (crash or timeout)", time.time() - start
        if int(done.group(1)) != 0:
            return False, "; ".join(fails)[:300] or f"{done.group(1)} failures", time.time() - start
        if code != 0:
            return False, f"editor exit code {code} (crash at shutdown?)", time.time() - start
        return True, "", time.time() - start
    if case.startswith("template:"):
        tid = case.split(":", 1)[1]
        text = template_script()
    else:
        base, _, value = case.partition("@")
        tid, text = case_script(base)
        matrix = matrix_of(base)
        if matrix and value:
            text = text.replace("{matrix}", value)
            env = dict(env or os.environ, **{matrix[0]: value})
        # Tests that need hardware / a runtime (e.g. OpenXR: Monado) only in that environment; extra
        # environment variables
        for var in re.findall(r"^#\s*requires:\s*(\S+)", text, re.M):
            if not os.environ.get(var):
                return None, f"{var} not set", time.time() - start
        if missing_renderer(text):
            return None, f"no {missing_renderer(text)} on this machine", time.time() - start
        extra = dict(kv.split("=", 1) for line in re.findall(r"^#\s*env:\s*(.+)$", text, re.M) for kv in line.split() if "=" in kv)
        if extra:
            env = dict(env or os.environ, **extra)
    name = "Reg_" + re.sub(r"[^A-Za-z0-9_]", "_", case)
    if not case.startswith("template:"):
        # Preparation commands (scripts in the repository, e.g. a fake release setup)
        for cmd in re.findall(r"^#\s*setup:\s*(.+)$", text, re.M):
            code, out = run(command(cmd), env=env)
            if code != 0:
                return False, f"setup failed: {cmd}: {out.strip()[-200:]}", time.time() - start
        if re.search(r"^#\s*hub\b", text, re.M):
            # Hub tests create no project copy: if the work folder was deleted (e.g. a disk cleanup) it is created again
            # here
            os.makedirs(WORK, exist_ok=True)
            script = os.path.join(WORK, f"_{name}.txt")
            with open(script, "w", encoding="utf-8") as f:
                f.write(text)
            code, result = run_hub(script, name, env)
            fails = [l for l in result.splitlines() if " FAIL " in l or l.startswith("FAIL")]
            done = re.search(r"DONE failures=(\d+)", result)
            if not done:
                return False, "hub automation did not finish (crash or timeout)", time.time() - start
            if int(done.group(1)) != 0:
                return False, "; ".join(fails)[:300] or f"{done.group(1)} failures", time.time() - start
            if code != 0:
                return False, f"hub exit code {code}", time.time() - start
            return True, "", time.time() - start
    # "# sample-project: <sample>": the script runs on a copy of Samples/<sample> instead of the template project (e.g. the
    # Parkour menu, 274)
    msp = re.search(r"^#\s*sample-project:\s*(\S+)", text, re.M)
    if msp:
        target = os.path.join(WORK, name)
        if os.path.isdir(target):
            shutil.rmtree(target)
        project = sample_project(msp.group(1), name)
    else:
        project = make_project(tid, name, env)
    if not project:
        return False, f"hub could not create a '{tid}' project", time.time() - start
    # Tests where the editor restarts itself (303 Open Project): "# second-project: <sample>" a copy of that sample
    # ({project2}), what comes after the "#@relaunch" line is a second script running in the restarted process
    # (CQ_RELAUNCH_AUTOMATION); both must finish
    second = None
    m2 = re.search(r"^#\s*second-project:\s*(\S+)", text, re.M)
    if m2:
        target = os.path.join(WORK, name + "_2")
        if os.path.isdir(target):
            shutil.rmtree(target)
        text = text.replace("{project2}", sample_project(m2.group(1), name + "_2"))
    if "\n#@relaunch\n" in text:
        text, relaunch = text.split("\n#@relaunch\n", 1)
        second = os.path.join(WORK, f"_{name}_relaunch.txt")
        with open(second, "w", encoding="utf-8") as f:
            f.write(relaunch)
        if os.path.exists(second + ".result.txt"):
            os.remove(second + ".result.txt")
        env = dict(env or os.environ, CQ_RELAUNCH_AUTOMATION=second)
    # A recording makes a new folder every time: the ones of an earlier try would be measured together with this one's
    for out in set(re.findall(r"^record_start .*\bout=" + re.escape(slashes(WORK)) + "/([A-Za-z0-9_-]+)", text, re.M)):
        shutil.rmtree(os.path.join(WORK, out), ignore_errors=True)
    script = os.path.join(WORK, f"_{name}.txt")
    with open(script, "w", encoding="utf-8") as f:
        f.write(text)
    code, result = run_editor(script, project, env)
    if second:
        result += "\n" + (open(second + ".result.txt").read() if os.path.exists(second + ".result.txt") else "")
    fails = [l for l in result.splitlines() if " FAIL " in l or l.startswith("FAIL")]
    dones = re.findall(r"DONE failures=(\d+)", result)
    if len(dones) < (2 if second else 1):
        return False, "automation did not finish (crash or timeout)" + (" in the restarted editor" if second and dones else ""), time.time() - start
    if any(int(d) != 0 for d in dones):
        return False, "; ".join(fails)[:300] or f"{sum(int(d) for d in dones)} failures", time.time() - start
    if code != 0:
        return False, f"editor exit code {code} (crash at shutdown?)", time.time() - start
    for cmd in re.findall(r"^#\s*check:\s*(.+)$", text, re.M):
        ccode, cout = run(command(cmd), env=env)
        if ccode != 0:
            CHECK_OUTPUT[case] = f"{cmd}\nexit code {ccode}\n{cout}"
            told = [l.strip() for l in cout.splitlines() if re.search(r"FAIL|WRONG|problem:|Error", l)]   # the lines that say what is wrong, not the last ones
            return False, "check failed: " + ("; ".join(told)[:400] or cout.strip()[-300:]), time.time() - start
    return True, "", time.time() - start


def all_cases():
    # zz_...: trials of a developer for one computer; they run only by name
    named = []
    for name in sorted(f[:-4] for f in os.listdir(CASES) if f.endswith(".txt") and not f.startswith("zz_")):
        matrix = matrix_of(name)
        named += [f"{name}@{v}" for v in matrix[1]] if matrix else [name]
    return [f"template:{t}" for t in hub_templates()] + [f"sample:{s}" for s in samples()] + named


def option(args, name, default=None):
    # Takes "--name value" out of the arguments
    if name not in args:
        return default
    i = args.index(name)
    value = args[i + 1]
    del args[i:i + 2]
    return value


def known_failures(path):
    rows = [l.split(None, 1) for l in open(path, encoding="utf-8").read().splitlines() if l.strip() and not l.startswith("#")]
    return [(r[0], r[1] if len(r) > 1 else "") for r in rows]


def known_reason(known, case):
    for name, reason in known:
        if case == name or (name.endswith("*") and case.startswith(name[:-1])):
            return reason or "known"
    return None


CHECK_OUTPUT = {}   # case -> what its failed "# check:" command wrote


def keep_evidence(folder, case):
    # What is needed to understand a failure on a machine nobody can look at
    name = re.sub(r"[^A-Za-z0-9_]", "_", case)
    target = os.path.join(folder, name)
    os.makedirs(target, exist_ok=True)
    result = os.path.join(WORK, f"_Reg_{name}.txt.result.txt")
    if os.path.exists(result):
        shutil.copy(result, target)
    for log in ("Conqueror.log", "ConquerorLauncher.log"):
        if os.path.exists(os.path.join(BIN, log)):
            with open(os.path.join(BIN, log), "rb") as f:
                f.seek(max(0, os.path.getsize(os.path.join(BIN, log)) - 400000))
                open(os.path.join(target, log), "wb").write(f.read())
    pictures = []
    for base, _, files in os.walk(os.path.join(WORK, "Reg_" + name)):
        if "Assets" not in base and "Library" not in base:
            pictures += [os.path.join(base, f) for f in files if f.endswith(".png") or (f.endswith(".txt") and "crash" in base)]
    for p in sorted(pictures, key=os.path.getmtime)[-6:]:
        shutil.copy(p, target)
    if case in CHECK_OUTPUT:
        open(os.path.join(target, "check.txt"), "w", encoding="utf-8").write(CHECK_OUTPUT.pop(case))
    # The files the case itself wrote ({work}/<name>; both values of a matrix): three of each folder, 40 MB together
    if case.startswith(("template:", "sample:")):
        return
    text = open(os.path.join(CASES, case.partition("@")[0] + ".txt"), encoding="utf-8").read()
    left = 40 << 20
    for name in dict.fromkeys(re.findall(r"\{work\}/([A-Za-z0-9_-]+)", text)):
        if name.startswith("Reg_"):
            continue
        for top in sorted(glob.glob(os.path.join(WORK, name + "*")))[:8]:
            files = [top]
            if os.path.isdir(top):   # (a recording lies in a folder of its own there: the first, the middle and the last picture)
                files = sorted(f for f in glob.glob(os.path.join(top, "**"), recursive=True) if os.path.isfile(f))
                files = list(dict.fromkeys(files[i] for i in (0, len(files) // 2, -1))) if files else []
            for f in files:
                if os.path.isfile(f) and f.endswith((".png", ".txt", ".csv", ".json", ".log")):
                    left -= os.path.getsize(f)
                    if left > 0:
                        shutil.copy(f, os.path.join(target, os.path.relpath(f, WORK).replace(os.sep, "_")))


def write_report(folder, results, known, not_run=()):
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "results.json"), "w", encoding="utf-8") as f:
        json.dump([{"case": c, "ok": ok, "why": why, "seconds": round(secs, 1), "runs": runs} for c, ok, why, secs, runs in results], f, indent=1)
    rows = [f"| {c} | {'known: ' + known_reason(known, c) if known_reason(known, c) else 'FAIL'} | {why.replace('|', '/')[:300]} | {secs:.0f} |"
            for c, ok, why, secs, _ in results if ok is False]
    unsteady = [c for c, ok, _, _, runs in results if ok and runs > 1]
    passing = [c for c, ok, *_ in results if ok and known_reason(known, c)]
    text = [f"{sum(1 for r in results if r[1])} passed, {len(rows)} failed, {sum(1 for r in results if r[1] is None)} skipped", ""]
    if rows:
        text += ["| Case | State | Reason | Seconds |", "|---|---|---|---|"] + rows + [""]
    if unsteady:
        text += ["Passed only when repeated: " + ", ".join(unsteady), ""]
    if passing:
        text += ["In the list of known failures, but they pass: " + ", ".join(passing), ""]
    if not_run:
        text += [f"Not run, the time was over ({len(not_run)}; the next night starts with other cases): " + ", ".join(not_run), ""]
    with open(os.path.join(folder, "summary.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(text))


def main():
    args = sys.argv[1:]
    shard, retry = option(args, "--shard"), int(option(args, "--retry", "0"))
    known_file, report_dir = option(args, "--known"), option(args, "--report")
    minutes = float(option(args, "--minutes", "0"))
    known = known_failures(known_file) if known_file else []
    clean = "--clean" in args
    if clean:
        args.remove("--clean")
    if "--list" in args:
        print("\n".join(all_cases()))
        return
    jobs = 1
    if "-j" in args:
        i = args.index("-j")
        jobs = max(1, int(args[i + 1]))
        del args[i:i + 2]
    # If a matrix test's name is given alone, every value runs (gl_profiles -> gl_profiles@4.6 ...)
    cases = []
    for c in args or all_cases():
        matrix = None if "@" in c or c.startswith(("template:", "sample:")) else matrix_of(c)
        cases += [f"{c}@{v}" for v in matrix[1]] if matrix else [c]
    if shard:
        part, parts = (int(x) for x in shard.split("/"))
        # The values of a matrix stay together: a later one is often compared with the picture of the first
        names = list(dict.fromkeys(c.split("@")[0] for c in cases))
        mine = set(names[part - 1::parts])
        cases = [c for c in cases if c.split("@")[0] in mine]
    if minutes:
        # Another case comes first every day, so that all of them have their turn although one night is too short for all
        names = list(dict.fromkeys(c.split("@")[0] for c in cases))
        first = int(time.time() // 86400) * 7 % max(1, len(names))
        order = {n: i for i, n in enumerate(names[first:] + names[:first])}
        cases.sort(key=lambda c: order[c.split("@")[0]])
    end = time.time() + minutes * 60 if minutes else float("inf")
    not_run = []
    results = []
    lock = threading.Lock()

    def attempt(c, env=None):
        # A case that is expected to fail on this machine is not repeated
        for n in range(1 + (0 if known_reason(known, c) else retry)):
            started = time.time()
            try:
                ok, why, secs = run_case(c, env)
            except Exception as e:   # one broken case does not end the suite
                ok, why, secs = False, f"{type(e).__name__}: {e}", time.time() - started
            if ok is not False:
                break
            if report_dir:
                keep_evidence(report_dir, c)
        if clean:
            for folder in ("", "_2"):
                shutil.rmtree(os.path.join(WORK, "Reg_" + re.sub(r"[^A-Za-z0-9_]", "_", c) + folder), ignore_errors=True)
        return ok, why, secs, n + 1

    def report(c, ok, why, secs, runs=1):
        with lock:
            results.append((c, ok, why, secs, runs))
            if ok and runs > 1:
                why = f"passed in run {runs}"
            print(f"{'SKIP' if ok is None else 'PASS' if ok else 'FAIL'}  {c:34s} {secs:6.1f} s  {why}", flush=True)

    if jobs == 1:
        for c in cases:
            if time.time() > end:
                not_run.append(c)
            else:
                report(c, *attempt(c))
    else:
        # Every worker with its own game save folder (XDG_DATA_HOME); time-sensitive (# serial) tests alone at the
        # end
        base = os.environ.get("XDG_DATA_HOME") or os.path.join(WORK, "_xdg")
        slots = list(range(jobs))
        slot_lock = threading.Lock()

        def worker(c):
            with slot_lock:
                slot = slots.pop()
            try:
                env = dict(os.environ, XDG_DATA_HOME=os.path.join(base, f"slot{slot}"))
                os.makedirs(env["XDG_DATA_HOME"], exist_ok=True)
                return attempt(c, env)
            finally:
                with slot_lock:
                    slots.append(slot)

        parallel = [c for c in cases if not is_serial(c)]
        serial = [c for c in cases if is_serial(c)]
        with ThreadPoolExecutor(max_workers=jobs) as ex:
            futures = {ex.submit(worker, c): c for c in parallel}
            for f in as_completed(futures):
                report(futures[f], *f.result())
        for c in serial:
            report(c, *attempt(c))
    restore_layout()
    if report_dir:
        write_report(report_dir, results, known, not_run)
    expected = [r for r in results if r[1] is False and known_reason(known, r[0])]
    failed = [r for r in results if r[1] is False and r not in expected]
    skipped = [r for r in results if r[1] is None]
    print(f"\n{len(results) - len(failed) - len(expected) - len(skipped)} / {len(results) - len(skipped)} passed" + (f", {len(skipped)} skipped" if skipped else "")
          + (f", {len(expected)} known failures of this kind of machine" if expected else "") + (f", {len(not_run)} not run, the time was over" if not_run else ""))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
