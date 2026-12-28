#!/usr/bin/env python3
"""Runs the web player in a real browser: packages a small game (Tools/Tests/cases/assets/web_player: smoke in front of a cube, water over cubes) with the
engine's own packager, opens it in a headless Chromium / Chrome and measures the picture. The web player was only compiled before: from 0.59.4 to
0.59.15 it ended with an exception before its first line and nobody noticed.

  python3 Tools/Tests/web_player.py --runtime <folder with conqueror.js + conqueror.wasm> [--graphics-api webgl2|webgpu] [--window] [--hdr-off] [--out <folder>]

Passes when the player shows the smoke fading in front of the cube and the shallow water (both shaders read the scene depth, checks/*.py), without
an uncaught exception, and asks the browser nothing in its frames that waits for the graphics process. The last picture, the browser's console and its own messages are left in --out.

On a computer without a graphics card Chrome cannot show a WebGPU canvas while headless (no swap chain, the device is lost): use --window on a virtual
display there, xvfb-run -a -s "-screen 0 1920x1080x24" python3 Tools/Tests/web_player.py --graphics-api webgpu --window ..."""
import argparse
import base64
import json
import os
import re
import select
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CASES = ROOT / "Tools" / "Tests" / "cases"
RESOURCES = ("Fonts", "Textures", "skybox", "Packages", "Scripting", "Logo")     # what Build Settings puts into a game


def find_browser():
    for name in ("chromium-browser", "chromium", "google-chrome", "google-chrome-stable", "chrome"):
        if shutil.which(name):
            return shutil.which(name)
    sys.exit("no Chromium / Chrome found (--browser)")


class Browser:
    """The DevTools protocol over the browser's own pipe (no extra Python package)"""

    def __init__(self, path, profile, flags, log):
        to_browser, self.write_fd = os.pipe()
        self.read_fd, from_browser = os.pipe()
        # The browser reads commands from descriptor 3 and answers on descriptor 4
        shell = 'exec "$0" "$@" 3<&%d 4>&%d' % (to_browser, from_browser)
        self.process = subprocess.Popen(["bash", "-c", shell, path, "--no-first-run", "--mute-audio", "--window-size=1280,900",
                                         f"--user-data-dir={profile}", "--remote-debugging-pipe", "--enable-logging=stderr", *flags, "about:blank"],
                                        pass_fds=(to_browser, from_browser), stdout=log, stderr=log, start_new_session=True)
        os.close(to_browser)
        os.close(from_browser)
        self.buffer, self.serial, self.session = b"", 0, None
        self.console, self.exceptions = [], []

    def receive(self, timeout):
        """The next message, or None after the timeout"""
        end = time.time() + timeout
        while b"\0" not in self.buffer:
            left = end - time.time()
            if left <= 0 or not select.select([self.read_fd], [], [], left)[0]:
                return None
            data = os.read(self.read_fd, 1 << 20)
            if not data:
                sys.exit("the browser ended")
            self.buffer += data
        text, self.buffer = self.buffer.split(b"\0", 1)
        message = json.loads(text)
        kind, params = message.get("method"), message.get("params", {})
        if kind == "Runtime.consoleAPICalled":
            self.console.append(" ".join(str(a.get("value", a.get("description", ""))) for a in params["args"]))
        elif kind == "Log.entryAdded":
            self.console.append("[browser] " + params["entry"]["text"])
        elif kind == "Runtime.exceptionThrown":
            details = params["exceptionDetails"]
            self.exceptions.append(details.get("exception", {}).get("description") or details.get("text", "exception"))
        return message

    def call(self, method, timeout=60, **params):
        self.serial += 1
        message = {"id": self.serial, "method": method, "params": params}
        if self.session:
            message["sessionId"] = self.session
        os.write(self.write_fd, json.dumps(message).encode() + b"\0")
        end = time.time() + timeout
        while time.time() < end:
            answer = self.receive(end - time.time())
            if answer and answer.get("id") == self.serial:
                if "error" in answer:
                    sys.exit(f"{method}: {answer['error']}")
                return answer["result"]
        sys.exit(f"{method}: no answer from the browser in {timeout} s")

    def close(self):
        try:
            os.killpg(self.process.pid, signal.SIGTERM)
            self.process.wait(10)
        except (ProcessLookupError, subprocess.TimeoutExpired):
            pass


def make_game(game, hdr=True):
    """The game folder a build makes: the project, the engine's resources and shaders (player_run.py uses it too)"""
    shutil.copytree(CASES / "assets" / "web_player", game)
    if not hdr:   # Post Processing > HDR off: the short path of phones and AR, the shaders write the finished colour themselves
        scene = game / "Assets" / "Scenes" / "Main.cqscene"
        text = scene.read_text(encoding="utf-8")
        scene.write_text(re.sub(r"^(\s*)AntiAliasing: \d+$", r"\g<0>\n\g<1>HDR: false", text, count=1, flags=re.M), encoding="utf-8")
    for name in RESOURCES:
        if (ROOT / "Resources" / name).is_dir():
            shutil.copytree(ROOT / "Resources" / name, game / "Resources" / name)
    shutil.copytree(ROOT / "Engine" / "src" / "Shaders", game / "Engine" / "src" / "Shaders")
    (game / "Engine" / "src" / "Core" / "Input").mkdir(parents=True)
    shutil.copy(ROOT / "Engine" / "src" / "Core" / "Input" / "default.cqinput", game / "Engine" / "src" / "Core" / "Input")
    return game


# A browser runs WebGL in another process: a question about the render state (cull face, depth function, scissor box ...) waits until that process has worked through
# everything sent before. In the FPS template these questions took more than half of every frame, so the player keeps the state itself (GLProfile.cpp, KeptState)
STATE = {0x0B45: "CULL_FACE_MODE", 0x0B72: "DEPTH_WRITEMASK", 0x0B74: "DEPTH_FUNC", 0x0BA2: "VIEWPORT", 0x0C10: "SCISSOR_BOX", 0x8009: "BLEND_EQUATION_RGB",
         0x80C8: "BLEND_DST_RGB", 0x80C9: "BLEND_SRC_RGB", 0x80CA: "BLEND_DST_ALPHA", 0x80CB: "BLEND_SRC_ALPHA", 0x883D: "BLEND_EQUATION_ALPHA"}
COUNT_QUESTIONS = """(() => { const P = WebGL2RenderingContext.prototype, asked = window.cqAsked = { frames: 0, names: {} };
const note = name => { asked.names[name] = (asked.names[name] || 0) + 1; };
for (const f of ["getParameter", "isProgram", "checkFramebufferStatus"]) { const real = P[f]; P[f] = function (a) { note(f === "getParameter" ? a : f); return real.apply(this, arguments); }; }
const raf = window.requestAnimationFrame; const tick = () => { asked.frames++; raf(tick); }; raf(tick); })()"""


def check_questions(browser, seconds=6):
    """(no question that waits for the graphics process in ordinary frames, one line about them)"""
    evaluate = lambda text: browser.call("Runtime.evaluate", returnByValue=True, expression=text)["result"].get("value")
    evaluate("cqAsked.frames = 0; cqAsked.names = {}; 0")
    end = time.time() + seconds
    while time.time() < end:
        browser.receive(end - time.time())
    asked = json.loads(evaluate("JSON.stringify(cqAsked)"))
    waits = {STATE.get(int(n), n) if n.isdigit() else n: c for n, c in asked["names"].items() if not n.isdigit() or int(n) in STATE}
    # (a pass that starts late may still ask once)
    passed = asked["frames"] > 0 and sum(waits.values()) <= max(4, 0.2 * asked["frames"])
    return passed, f"questions that wait for the graphics process: {waits or 'none'} in {asked['frames']} frames"


CHECKS = (("smoke", ["particles_soft_depth.py"]), ("water", ["water_scene_depth.py", "0.3", "0.75", "0.9", "1.0"]))


def check_picture(picture, hdr=True):
    """(everything is right, one line per check)"""
    lines, passed = [], True
    for name, command in CHECKS:
        least = ["0.03"] if name == "smoke" and not hdr else []
        r = subprocess.run([sys.executable, str(CASES / "checks" / command[0]), str(picture), *command[1:], *least], capture_output=True, text=True)
        lines.append(name + ": " + " / ".join((r.stdout + r.stderr).strip().splitlines()))
        passed = passed and r.returncode == 0
    return passed, lines


def main():
    ap = argparse.ArgumentParser(description="Run the web player in a headless browser and measure its picture")
    ap.add_argument("--runtime", required=True, help="folder with conqueror.js + conqueror.wasm")
    ap.add_argument("--graphics-api", choices=["webgl2", "webgpu"], default="webgl2")
    ap.add_argument("--browser", help="Chromium / Chrome (default: the first one found)")
    ap.add_argument("--out", default="web-player-test", help="folder for the site, the last picture and the console")
    ap.add_argument("--window", action="store_true", help="a browser window on the X display instead of a headless browser")
    ap.add_argument("--hdr-off", action="store_true", help="the scene with Post Processing > HDR off")
    ap.add_argument("--inject", help="a JavaScript file that runs in the page before the player (diagnosis: wrap WebGL calls ...)")
    ap.add_argument("--seconds", type=float, default=240, help="time limit until the picture is right")
    args = ap.parse_args()
    for name in ("conqueror.js", "conqueror.wasm"):
        if not (Path(args.runtime) / name).is_file():
            sys.exit(f"{Path(args.runtime) / name} does not exist")

    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(prefix="cq-web-"))
    server = browser = None
    try:
        game = make_game(work / "game", not args.hdr_off)
        subprocess.run([sys.executable, str(ROOT / "Tools" / "Web" / "package_web.py"), str(game), "--out", str(work / "site"), "--runtime", args.runtime,
                        "--no-threads", "--compression", "none", "--graphics-api", args.graphics_api], check=True)
        with socket.socket() as s:
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        server = subprocess.Popen([sys.executable, str(ROOT / "Tools" / "Web" / "serve.py"), str(work / "site"), "--port", str(port)],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        # Software rendering: the same picture on every computer, no graphics card needed
        flags = ["--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist", "--no-sandbox" if os.environ.get("CI") else "--disable-sync",
                 "--ozone-platform=x11" if args.window else "--headless=new"]
        if args.graphics_api == "webgpu":
            flags += ["--enable-unsafe-webgpu", "--enable-features=Vulkan", "--use-vulkan=swiftshader", "--use-webgpu-adapter=swiftshader"]
        browser_log = open(out / "browser.log", "wb")   # the browser's own messages (a graphics process that ended ...)
        browser = Browser(args.browser or find_browser(), str(work / "profile"), flags, browser_log)
        target = browser.call("Target.createTarget", url="about:blank")["targetId"]
        browser.session = browser.call("Target.attachToTarget", targetId=target, flatten=True)["sessionId"]
        for domain in ("Runtime", "Log", "Page"):
            browser.call(domain + ".enable")
        if args.graphics_api == "webgl2":
            browser.call("Page.addScriptToEvaluateOnNewDocument", source=COUNT_QUESTIONS)
        if args.inject:
            browser.call("Page.addScriptToEvaluateOnNewDocument", source=Path(args.inject).read_text(encoding="utf-8"))
        started = time.time()
        browser.call("Page.navigate", url=f"http://127.0.0.1:{port}/index.html")

        picture, results, passed = out / "web_player.png", ["no picture"], False
        while time.time() - started < args.seconds and not passed:
            end = time.time() + 4
            while time.time() < end:
                browser.receive(end - time.time())
            broken = browser.exceptions or [l for l in browser.console if "WebAssembly.Exception" in l or "RuntimeError" in l or "Aborted(" in l]
            rect = browser.call("Runtime.evaluate", returnByValue=True, expression="(() => { const c = document.querySelector('canvas'); if (!c) return null; "
                                "const r = c.getBoundingClientRect(); return { x: r.x, y: r.y, width: r.width, height: r.height, scale: 1 }; })()")["result"].get("value")
            if rect and rect["width"] > 10:
                picture.write_bytes(base64.b64decode(browser.call("Page.captureScreenshot", timeout=120, format="png", clip=rect)["data"]))
                passed, results = check_picture(picture, not args.hdr_off)
            if broken:
                passed = False
                results.append("the player ended: " + str(broken[0])[:400])
                break
        if passed and args.graphics_api == "webgl2":
            passed, line = check_questions(browser)
            results.append(line)
        (out / "web_player.log").write_text("\n".join(browser.console + ["EXCEPTION " + e for e in browser.exceptions]), encoding="utf-8")
        for line in results:
            print(line)
        # The picture can be right while a pass or a program does not work: errors of the graphics API fail the test too
        errors = [l for l in browser.console if any(e in l for e in ("INVALID_OPERATION", "compile error", "link failed", "alidation", "is invalid"))]
        for line in list(dict.fromkeys(errors))[:20]:
            print("console:", line[:300])
        passed = passed and not errors
        if not passed:
            lines = (out / "browser.log").read_text(encoding="utf-8", errors="replace").splitlines()
            for line in [l for l in lines if re.search(r"gpu|GPU|vulkan|Vulkan|dawn|webgpu|exit|crash|signal|FATAL|CHECK", l) and "CONSOLE" not in l][:25]:
                print("browser:", line[:300])
        print(f"{'PASS' if passed else 'FAIL'} web player, {args.graphics_api}, {time.time() - started:.0f} s")
        return 0 if passed else 1
    finally:
        if browser:
            browser.close()
        if server:
            server.terminate()
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
