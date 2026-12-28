# Testing and automation
<!-- icon: console | summary: Driving the editor from scripts, screenshots, pixel checks and the regression workflow. -->

The editor and the player can be driven by a plain-text script. This is how the engine's own features are tested and
it is available for game projects too (smoke tests, screenshots for store pages, performance captures).

## Running a script

```sh
cat > /tmp/smoke.txt <<'EOF'
wait 30
open_scene Assets/Scenes/Main.cqscene
focus Game
play
wait 120
game_pixel_world 0 1 0 r >100
screenshot /tmp/smoke.png
stop
quit
EOF
CQ_AUTOMATION=/tmp/smoke.txt ./build/bin/conquerorsengine /path/to/MyGame
cat /tmp/smoke.txt.result.txt
```

Each line is one command; `#` starts a comment. The result file lists every command with `OK` or `FAIL <reason>` and
ends with `DONE failures=<n>`. The process exit code is 0 when the script ran to the end.

Built games accept the same variable (`CQ_AUTOMATION=... ./MyGame`) with the runtime subset of commands.

## Common commands

| Command | Purpose |
|---------|---------|
| `wait <frames>`, `wait_until <condition>` | let frames pass / wait for a condition |
| `wait_until 5000 view_size <Game\|Viewport> <w> <h>` | make the picture of that view exactly this big, on every system |
| `new_scene`, `open_scene <path>`, `save_scene` | scene management |
| `create_primitive <shape> <name> x y z`, `entity create/move/rotate/scale` | build test scenes |
| `comp add/set/expect <entity> <component> [field value]` | add components, set and check fields |
| `script add <entity> <file>`, `script expect <entity> <field> <cond>` | attach scripts, check script state |
| `play`, `stop`, `pause` | play mode |
| `key`, `click`, `move`, `gamepad ...` | simulated input |
| `game_pixel_world x y z <channel> <cond>` | colour of a world point in the Game view |
| `game_region u0 v0 u1 v1 <channel> <min/max/mean> <cond>` | statistics over a Game view region |
| `screenshot <png>` | capture the window |
| `profiler record on`, `profiler export <json>`, `profiler report` | performance capture (Chrome trace format) |
| `cvar <name> <value>` | set a console variable |
| `docs_dump <dir>` | write the registries used to generate the reference docs |

The complete list with descriptions is in [Automation commands](../Reference/Automation.md).

## Graphics backends

Set `CQ_RENDERER=vulkan|d3d11|d3d12|metal|opengl` to run the same script on another backend; the translation layers
are expected to produce the same pixels (within a few values) as OpenGL. The Windows build can be tested on Linux
under Wine (use a Wine virtual desktop, `wine explorer /desktop=name,1920x1080 conquerorsengine.exe ...`, so the window
does not start minimized).

## Headless runs

On a machine without a display, run inside a headless compositor, e.g.
`dbus-run-session -- mutter --headless --virtual-monitor 1920x1080 -- sh -c 'CQ_AUTOMATION=... ./conquerorsengine ...'`.

## Regression tests

`Tools/Tests/regression.py` runs the engine's regression suite through the editor's automation:

```sh
python3 Tools/Tests/regression.py --list             # every case
python3 Tools/Tests/regression.py                    # run all (about 30 minutes)
python3 Tools/Tests/regression.py template:vr vr_rig # run some
```

- `template:<id>`: one case per hub template. The hub creates a fresh project, the editor presses Play for 240 frames.
  Passes with 0 script errors.
- `Tools/Tests/cases/<name>.txt`: automation scripts for specific features (AR plane detection, VR snap turn and
  two-eye view, Feature Test joint chain, `EntityGetBounds` with children, building the game for this PC). The
  `# template: <id>` header names the project the case runs on. Check scripts in `cases/checks/` create an entity
  named `RegressionCheckOK` when their condition holds.

- `<case>@<backend>` runs a case with another graphics API: `particles_soft_depth@vulkan`, `water_scene_depth@d3d11`, `@d3d12` (Windows),
  `@metal` (macOS).

The web player has its own test. It opens a small scene (a fading particle in front of a cube, water over two steps) in a headless Chrome / Chromium
with a software graphics device and measures the picture:

```sh
python3 Tools/Tests/web_player.py --runtime build-web/bin                        # WebGL 2
python3 Tools/Tests/web_player.py --runtime build-web/bin --graphics-api webgpu  # a player built with Dawn
```

On a computer without a graphics card Chrome shows a WebGPU picture only in a window: add `--window` and start the test on a virtual
display (`xvfb-run -a -s "-screen 0 1920x1080x24" python3 Tools/Tests/web_player.py ... --window`).

The last picture, the browser's console and its own messages are written to `web-player-test/` (`--out <folder>`). Errors of the graphics API in the
console (a program that does not link, a call the browser rejects) fail the test too.

Every case must also leave the editor with exit code 0: a crash while shutting down (for example a GPU resource freed
after the GL context) fails the case. On a headless machine set `CQ_RUNNER` (editor) and `CQ_HUB_RUNNER` (hub) to
wrappers that start them inside a compositor; set `XDG_DATA_HOME` to keep test saves away from your own.

Useful options for a long run:

| Option | What it does |
|--------|--------------|
| `--shard 2/6` | Runs the second of six parts, so that several machines share the suite. All values of a `# matrix:` case are in the same part |
| `--minutes 290` | Starts no case after that time and names the ones that did not run. Every day begins with another case |
| `--retry 1` | Repeats a failed case once. A case that passes only then is listed as unsteady |
| `--known <file>` | Lines of `<case> <reason>`: cases this kind of machine cannot pass. They run and are listed, but do not fail the run |
| `--report <folder>` | Writes the results, a summary and, for every failed case, its log, its last pictures, the files it wrote and what its check printed |
| `--clean` | Deletes the project of a case when it is over |

Environment variables for a machine that is not a normal desktop computer:

| Variable | What it does |
|----------|--------------|
| `CQ_AUTOMATION_SLOWER=4` | Multiplies the time limits of every script (`timeout`, `wait_until`, `frame_time expect_max` and `expect_mean`) by 4, for a machine without a graphics card |
| `CQ_TEST_ROUNDING=1` | For a machine whose processor draws: the tests that compare two shader programs allow single pixels that were rounded differently |
| `CQ_WINDOW_SIZE=1920x1043` | The main window has this size instead of filling the screen, so that a test looks at the same place on every system |
| `CQ_PROCESS_TIMEOUT=600` | A program that runs longer than this many seconds is ended. Its child processes and the call stack of every thread are printed first (`gdb` on Linux, `cdb` on Windows, `sample` on the Mac) |
| `CQ_SYSTEM_DUMPS=<folder>` | Windows: where the system writes its own minidumps (`Tools/Tests/ci/windows_dumps.ps1` turns them on). They are opened for a case whose program crashed |
| `CQ_FIXED_FPS=60` | Every frame advances the game by 1/60 s, however long it took to draw. What moves is then at the same place in the same frame as on a fast machine |
| `CQ_TEST_RENDERERS="d3d11 d3d12"` | The graphics APIs this machine has a driver for. Cases that run once per API use these, cases about another API are skipped |
| `CQ_RENDERER_ONLY=1` | The engine does not try another graphics API when the wanted one does not start |

Many tests measure a fixed place of the picture. So that a new toolbar button does not move those places, the test runner starts the editor with
`CQ_TOOLBAR_WIDTH=1530`: the default layout leaves the toolbar that many pixels and gives the rest to the Inspector. A test of the real default layout
has the header `# env: CQ_TOOLBAR_WIDTH=0`.

## Testing the player

`Tools/Tests/player_run.py` starts the player (the program inside every built game) with a small scene and measures its picture: smoke in front of a
cube, water over two steps. It works on every desktop system:

```sh
python3 Tools/Tests/player_run.py --runtime build/bin/conquerorsruntime --out player-test
python3 Tools/Tests/player_run.py --runtime build/bin/conquerorsruntime --renderer vulkan --expect vulkan
python3 Tools/Tests/player_run.py --runtime build/bin/conquerorsruntime --hdr-off   # the same scene with HDR off (web_player.py has it too)
```

`Tools/Tests/ci/android_emulator.sh <folder with x86_64/libconqueror.so> <output folder> [API level]` does the same on an Android emulator. It also sends the
game to the background, brings it back, turns the screen and starts it ten times more.

`Tools/Tests/ci/crash_report.py <bin folder> <output folder>` crashes the player in three ways and checks the report: the reason, the callers inside the
engine, the last lines of the log and, on Windows, the minidump.

When a program ends before its script does, the runner prints the exit code, the end of the log and every crash report it finds: the engine's own, the
minidumps of Windows and the reports of macOS.

## What GitHub checks

`.github/workflows/ci.yml` runs on every push and pull request:

| System | Checks |
|--------|--------|
| Linux x64 | Build without warnings in our own code, editor on OpenGL 4.5, 4.1, 3.3 and OpenGL ES 3.2, every shader, Android package, player on OpenGL and Vulkan, editor and player in a Wayland session, crash report |
| Linux ARM64 | Build, editor, every shader, player |
| Linux on 32-bit ARM and x86, RISC-V, PowerPC, LoongArch | Build, player on a Debian of that processor |
| Embedded Linux | Build, player on Wayland with OpenGL ES |
| Sanitizers | Editor built with AddressSanitizer and UndefinedBehaviorSanitizer, several templates played |
| Windows x64 and ARM64 | Build, Launcher, editor and every shader on Direct3D 11 and 12, player, a project set to Vulkan or OpenGL without a driver for it, crash report, Windows Defender finds nothing in our programs |
| Windows x64 with Mesa's software drivers | Editor, every shader and player on OpenGL and Vulkan |
| macOS (Apple Silicon and Intel) | Build, editor on Metal, player, a Mac without Metal, crash report, iOS Simulator |
| Web | Build, player in Chrome with WebGL 2 and WebGPU |
| Android 9, 14 and 16 | Build, a packaged game in the emulator |
| FreeBSD, OpenBSD, NetBSD | Build; editor and player in `bsd-smoke.yml` when main moves |
| GNU/Hurd, HarmonyOS | Build, and a check that the system has every library and function the program needs |

`.github/workflows/release.yml` runs the player of the Linux, Windows and macOS packages with a game from another folder before anything is published.

The case `shader_math` asks every graphics API whether `isnan()` and `isinf()` of a shader answer right. The temporal effects keep broken pixels out of
their history with them.

`.github/workflows/tests.yml` runs the whole suite on Linux, Windows and macOS every night when something changed, and by hand (Actions > Whole suite > Run
workflow, also for a few chosen cases). `Tools/Tests/ci/linux.txt`, `windows.txt` and `macos.txt` list the cases that need a graphics card, each with the reason.
The Linux machines draw with Mesa 26 from the kisak PPA: Ubuntu 24.04's Mesa 25.2.8 leaves single pixels with a wrong colour when the processor draws.
