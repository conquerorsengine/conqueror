#!/usr/bin/env python3
"""Engine regression tests: hub templates and targeted feature checks, run through the editor's automation.

usage: regression.py [--list] [-j N] [case ...]       (no cases = everything; -j N runs N editors at the same time)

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
Projects are made in ~/.cache/cq-build/regression. Game saves go to XDG_DATA_HOME (set it to keep tests away from
your own saves).
"""
import os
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
    return [sys.executable] + parts[1:] if parts and parts[0] == "python3" else parts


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


def run(cmd, env=None, cwd=None):
    # In a parallel run (-j) every worker's environment (its own game save folder) comes from
    # run_case
    # CQ_PROCESS_TIMEOUT (seconds, default none): a hung program is killed so one case cannot stop the whole run (CI)
    limit = float(os.environ.get("CQ_PROCESS_TIMEOUT", "0")) or None
    try:
        p = subprocess.run(cmd, env=env, cwd=cwd, capture_output=True, text=True, check=False, timeout=limit)
    except subprocess.TimeoutExpired as e:
        out = (e.stdout.decode(errors="replace") if isinstance(e.stdout, bytes) else (e.stdout or "")) + "\nPROCESS TIMEOUT after %ss" % limit
        return 124, out
    return p.returncode, (p.stdout or "") + (p.stderr or "")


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
    runner = os.environ.get("CQ_RUNNER")
    if runner:
        code, out = run([bash_exe(), runner, script, project], env=env)
        m = re.search(r"ENGINE_EXIT=(\d+)", out)
        code = int(m.group(1)) if m else code
    else:
        code, out = run([exe("conquerorsengine", "ConquerorsEngine", "ConquerorEngine"), project], env=dict(env or os.environ, CQ_AUTOMATION=script, CQ_AUDIO_NULL="1"), cwd=BIN)
    result = open(script + ".result.txt", encoding="utf-8", errors="replace").read() if os.path.exists(script + ".result.txt") else ""
    if "DONE failures=" not in result:
        death_report(script, code, out, project)
    return code, result


PRINT_LOCK = threading.Lock()


def symbolized_offsets(report):
    import glob
    cdb = (glob.glob(r"C:\Program Files*\Windows Kits\10\Debuggers\x64\cdb.exe") or [None])[0]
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
    import glob
    cdb = (glob.glob(r"C:\Program Files*\Windows Kits\10\Debuggers\x64\cdb.exe") or [None])[0]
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


def death_report(script, code, out, project=None):
    # The editor ended before its automation finished (a crash, a kill, a timeout): what is needed to find the cause is printed at once
    # and kept next to the script (<script>.death.txt), before the next case's editor overwrites the logs: the exit code (Windows:
    # 0xC0000005 access violation, 0xC0000374 heap corruption, 0xC0000409 fast fail / stack buffer overrun, 0xC00000FD stack overflow),
    # the start-up trace (Windows, every stage written at once), the end of the editor's log and the crash dumps
    lines = [f"=== the editor ended before its automation finished: {os.path.basename(script)}",
             f"exit code: {code} (0x{code & 0xFFFFFFFF:08X})"]
    if out and out.strip():
        lines += ["--- process output (end):"] + out.strip().splitlines()[-150:]
    local = os.environ.get("LOCALAPPDATA")
    if local:
        trace = os.path.join(local, "ConquerorsEngine", "Logs", "ConquerorStartup.log")
        lines += [f"--- {trace}:"] + tail_lines(trace, 40)
    lines += ["--- Conqueror.log (end):"] + tail_lines(os.path.join(BIN, "Conqueror.log"), 40)
    for dumps in ([os.path.join(project, "crash_dumps")] if project else []) + ([os.path.join(local, "ConquerorsEngine", "crash_dumps")] if local else []) + [os.path.join(BIN, "crash_dumps")]:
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
    return (m.group(1) if m else "empty"), text.replace("{dir}", slashes(CASES)).replace("{work}", slashes(WORK)).replace("{bin}", slashes(BIN))


def template_script():
    return "\n".join(["wait 30", "focus Game", "script_errors mark", "play", "wait 240", "script_errors expect 0", "stop", "quit"]) + "\n"


def matrix_of(name):
    # "# matrix: VAR=v1 v2 ..." -> (VAR, [v1, v2, ...]) or None
    path = os.path.join(CASES, name + ".txt")
    if not os.path.exists(path):
        return None
    m = re.search(r"^#\s*matrix:\s*([A-Za-z_][A-Za-z0-9_]*)=(.+)$", open(path, encoding="utf-8").read(), re.M)
    return (m.group(1), m.group(2).split()) if m else None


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
            return False, f"check failed: {cout.strip()[-300:]}", time.time() - start
    return True, "", time.time() - start


def all_cases():
    named = []
    for name in sorted(f[:-4] for f in os.listdir(CASES) if f.endswith(".txt")):
        matrix = matrix_of(name)
        named += [f"{name}@{v}" for v in matrix[1]] if matrix else [name]
    return [f"template:{t}" for t in hub_templates()] + [f"sample:{s}" for s in samples()] + named


def main():
    args = sys.argv[1:]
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
    results = []
    lock = threading.Lock()

    def report(c, ok, why, secs):
        with lock:
            results.append((c, ok, why))
            print(f"{'SKIP' if ok is None else 'PASS' if ok else 'FAIL'}  {c:34s} {secs:6.1f} s  {why}", flush=True)

    if jobs == 1:
        for c in cases:
            report(c, *run_case(c))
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
                return run_case(c, env)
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
            report(c, *run_case(c))
    restore_layout()
    failed = [r for r in results if r[1] is False]
    skipped = [r for r in results if r[1] is None]
    print(f"\n{len(results) - len(failed) - len(skipped)} / {len(results) - len(skipped)} passed" + (f", {len(skipped)} skipped" if skipped else ""))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
