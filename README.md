# Conqueror's Engine (Libre Engine)

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="Resources/Logo/Conqueror_Logo.svg">
    <img alt="Conqueror's Engine" src="Resources/Logo/Conqueror_Logo_Dark.svg" width="420">
  </picture>
</p>

<p align="center">
  A 2D/3D game engine and editor written in C++23.<br>
  You can make games with the scripting language of your choice.
</p>

<p align="center">
  <a href="https://github.com/conquerorsengine/conqueror/releases/latest"><img alt="release" src="https://img.shields.io/github/v/release/conquerorsengine/conqueror?labelColor=141418&color=2563eb"></a>
  <a href="https://github.com/conquerorsengine/conqueror/actions/workflows/ci.yml"><img alt="tests" src="https://img.shields.io/github/actions/workflow/status/conquerorsengine/conqueror/ci.yml?branch=main&label=tests&labelColor=141418"></a>
  <a href="LICENSE"><img alt="license" src="https://img.shields.io/badge/license-MPL--2.0-2563eb?labelColor=141418"></a>
  <a href="https://github.com/conquerorsengine/conqueror/graphs/contributors"><img alt="contributors" src="https://img.shields.io/github/contributors/conquerorsengine/conqueror?labelColor=141418&color=2563eb"></a>
</p>

<p align="center">
  <a href="https://conquerorsengine.com">Website</a> ·
  <a href="https://conquerorsengine.com/docs">Docs</a> ·
  <a href="https://conquerorsengine.com/discord">Discord</a>
</p>

**Version:** 0.59.16

**Developed & maintained by [TurcoLabs](https://github.com/TurcoLabs).**

## Documentation

Guides and generated reference pages are in [Docs/](Docs/README.md): [getting started](Docs/Learn/01-GettingStarted.md),
[editor](Docs/Learn/02-Editor.md), [scripting](Docs/Learn/06-Scripting.md), [rendering](Docs/Learn/10-Rendering.md), [platforms](Docs/Learn/24-Platforms.md),
[testing](Docs/Learn/28-Testing.md), and the full [component](Docs/Reference/Components.md), [scripting API](Docs/Reference/ScriptingAPI.md),
[console variable](Docs/Reference/ConsoleVariables.md) and [automation](Docs/Reference/Automation.md) references.

## Images

![Conqueror Engine Editor](Resources/EngineImages/EI/Editor.png)
![Conqueror Launcher](Resources/EngineImages/EI/Launcher.png)

## Features

- **Rendering:** HDR PBR forward renderer with cascaded shadows, image-based lighting, reflection probes, lightmaps, SSAO and bloom; many anti-aliasing methods and upscalers (FSR, NVIDIA Image Scaling, TAAU and more); OpenGL, Vulkan, Direct3D 11, Direct3D 12 and Metal backends
- **2D:** batched 2D renderer, sprite editor, tilemaps (square and hex), particles, terrain, Shader Graph
- **Editor:** docking editor with Hierarchy, Inspector, Content Browser, Viewport, Game view, Profiler, Timeline, Animator, Audio Mixer, Terrain, Tile Palette, Sprite Editor, Shader Graph, Visual Scripting and a code editor with completion for every language; prefabs, undo/redo, play mode, project hub with templates
- **Physics:** 3D with Jolt (or MuJoCo), 2D with Box2D
- **Systems:** ECS, skeletal animation and animator, audio with a mixer, UI canvas, grid / hex system with A* pathfinding, multiplayer (ENet)
- **Build pipeline** producing a standalone game folder

Every feature in detail: [Features](Docs/Features.md), [graphics backends](Docs/GraphicsBackends.md).

**Scripting** — every language talks to the engine through the same `nativebridge` function table (1,300+ functions):

| Language | Runtime |
|----------|---------|
| ConquerorScript (`.cqs`) | own compiler + VM with an sljit JIT |
| LuaQ (`.luaq`) | our own Lua dialect: superset of Lua 5.4 and Luau (bitwise ops, goto, `<close>`, types, `continue`) plus classes, enums, `match`, `?.`/`??`, arrow functions, default parameters, `defer`, destructuring, spread and `async`/`await`; compiled to Luau with line numbers preserved and run on the embedded Luau VM |
| C# (`.cs`) | .NET via hostfxr (if a .NET SDK is installed) |
| Python (`.py`) | embedded CPython (if the development files are found) |
| Java (`.java`) | JNI (if a JDK is found) |
| C++ (`.cpp`) | compiled to a shared library with the system compiler, C ABI boundary |
| C (`.c`) | real C23 (not C++), same automatic shared-library build and C ABI |
| Rust (`.rs`) | compiled with `rustc` into a cdylib (no cargo needed); `script!` macro for Inspector fields |
| Zig (`.zig`) | compiled with `zig build-lib` (Zig 0.14–0.17); fields and methods found by comptime reflection |
| Visual scripts (`.cqgraph`) | node graphs transpiled to ConquerorScript |

## Platform status

Linux (primary platform), Windows, macOS, iOS / iPadOS, Web (WebAssembly), Android, Android Automotive, Automotive Grade Linux, QNX, HarmonyOS and FreeBSD / OpenBSD / NetBSD. Some of them are built and tested in CI or an emulator but not yet run on a real device; what is tested where is in [Platform status](Docs/PlatformStatus.md).

## Sample games

Three complete games made only with the engine live in `Samples/` (open the `.cqproj` in the editor and press Play):

| | |
|---|---|
| ![Tetris](Resources/EngineImages/Samples/Tetris.png) | **[Tetris](Samples/Tetris/README.md)** — modern-guideline falling blocks: SRS rotation with wall kicks, 7-bag, hold, ghost, lock delay, T-spins, back-to-back, combos, perfect clears, effects, menus and saved best score. |
| ![Parkour](Resources/EngineImages/Samples/Parkour.png) | **[Parkour](Samples/Parkour/README.md)** — first-person time trial with 24 levels in six themed worlds and a level-select menu: sprint, double jump, wall-run, wall-jump, slide, ledge mantle, jump pads, moving platforms, checkpoints with splits, medals and saved records. |
| ![Ember Trail](Resources/EngineImages/Samples/EmberTrail.png) | **[Ember Trail](Samples/EmberTrail/README.md)** — original 2D pixel-art platformer: six levels in three worlds, autotiled tilemaps, dash, stomp, springs, moving and crumbling platforms, 2D-lit caves, sun shards, medals and a level-select screen. |

All three are covered by the automated tests (every Parkour and Ember Trail level is completed end-to-end by a scripted autopilot; Ember Trail's solutions are found by a solver and replay tick-exact in the engine).

## Requirements

- CMake 3.20 or newer and a C++23 compiler (GCC 13+, Clang 17+, MSVC 2022)
- A GPU with OpenGL 4.6, Vulkan 1.2+, Direct3D 11 or Direct3D 12
- Linux: X11/Wayland development packages
- Optional: Python 3 development files, a JDK, a .NET SDK (enable those scripting languages); MuJoCo runtime for the MuJoCo physics backend

## Building from Source

```bash
# Dependencies (Fedora)
sudo dnf install cmake gcc-c++ mesa-libGL-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel \
    wayland-devel libxkbcommon-devel

git clone https://github.com/conquerorsengine/conqueror.git
cd conqueror
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

FreeBSD, Windows, all CMake options, running the editor and the project structure: [Building from source](Docs/BuildingFromSource.md).

## Scripting examples

ConquerorScript:

```
using nativebridge;

script PlayerController : ConquerorScript
{
    [Header("Movement")]
    [Tooltip("Units per second")]
    [Range(1, 20)]
    public float moveSpeed = 5.0;

    func Start() { LogInfo("Player ready"); }

    func Update(dt)
    {
        // IsKeyPressed = held, IsKeyDown = pressed this frame, IsKeyUp = released this frame
        var move = 0.0;
        if (IsKeyPressed(Key.A)) { move = -1.0; }
        if (IsKeyPressed(Key.D)) { move = 1.0; }
        var v = GetLinearVelocity();
        SetLinearVelocity(move * moveSpeed, v.y, v.z);
        if (IsKeyDown(Key.Space)) { AudioPlayOneShot("Assets/Audio/jump.wav"); }
    }

    func OnCollisionEnter(other, name) { LogInfo("Hit " + name); }
}
```

The same script in the other languages: [Scripting examples](Docs/ScriptingExamples.md). More in [Scripting](Docs/Learn/06-Scripting.md) and [Native scripting](Docs/Learn/08-NativeScripting.md).

## Third-Party Libraries

The libraries in `External/` and their licenses: [Third-party libraries](Docs/ThirdPartyLibraries.md).

## License

Conqueror's Engine (Libre Engine) is developed and maintained by [**TurcoLabs**](https://github.com/TurcoLabs) and licensed under the [Mozilla Public License 2.0](LICENSE).
MPL-2.0 is file-level copyleft: if you distribute a modified version of the engine, the engine source files you changed
must stay under MPL-2.0 and their source must be made available. Your own game code, scripts and assets are yours and can
use any license, including closed source.

Third-party libraries in the `External/` directory retain their original licenses.

## Contact

- LinkedIn: [Fazli Ozlemis](https://www.linkedin.com/in/fazl%C4%B1-%C3%B6zlemi%C5%9F-3929673b0/)
- Email: mail@conquerorsengine.com
