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
  <a href="https://github.com/conquerorsengine/conqueror/releases/latest"><img alt="release" src="https://raw.githubusercontent.com/conquerorsengine/conqueror/badges/release.svg"></a>
  <a href="https://github.com/conquerorsengine/conqueror/actions/workflows/ci.yml"><img alt="tests" src="https://raw.githubusercontent.com/conquerorsengine/conqueror/badges/tests.svg"></a>
  <a href="LICENSE"><img alt="license" src="https://raw.githubusercontent.com/conquerorsengine/conqueror/badges/license.svg"></a>
  <a href="https://github.com/conquerorsengine/conqueror/stargazers"><img alt="stars" src="https://raw.githubusercontent.com/conquerorsengine/conqueror/badges/stars.svg"></a>
  <a href="https://github.com/conquerorsengine/conqueror/graphs/contributors"><img alt="contributors" src="https://raw.githubusercontent.com/conquerorsengine/conqueror/badges/contributors.svg"></a>
</p>

<p align="center">
  <a href="https://conquerorsengine.com">Website</a> ·
  <a href="https://conquerorsengine.com/docs">Docs</a> ·
  <a href="https://conquerorsengine.com/discord">Discord</a>
</p>

**Version:** 0.59.18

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

- **Rendering:** a PBR renderer with shadows, reflections, lightmaps and post effects, on OpenGL, Vulkan, Direct3D and Metal
- **2D and 3D:** sprites, tilemaps, terrain, particles and physics (Jolt and Box2D)
- **Editor:** Hierarchy, Inspector, Content Browser, Timeline, Animator, Shader Graph and a code editor, with prefabs, undo/redo and play mode
- **Also built in:** animation, audio, UI, A* pathfinding and multiplayer
- **Export** your game as a standalone folder

More: [all features](Docs/Features.md), [graphics backends](Docs/GraphicsBackends.md).

**Scripting:** write your game in any of these languages. All of them use the same engine API (1,300+ functions).

| Language | What it is |
|----------|------------|
| ConquerorScript (`.cqs`) | our own language, with its own compiler and VM |
| LuaQ (`.luaq`) | our own Lua dialect, built on Lua 5.4 and Luau, with classes, enums, `match` and `async`/`await` |
| C# (`.cs`) | .NET (needs a .NET SDK) |
| Python (`.py`) | embedded CPython |
| Java (`.java`) | JNI (needs a JDK) |
| C++ (`.cpp`) | compiled with the system compiler |
| C (`.c`) | compiled with the system compiler |
| Rust (`.rs`) | compiled with `rustc` |
| Zig (`.zig`) | compiled with `zig` |
| Visual scripts (`.cqgraph`) | node graphs, converted to ConquerorScript |

## Platform status

Linux, Windows, macOS, iOS, Android and the Web, plus a few more. Some are only tested in CI or an emulator, not on real devices yet. Details: [Platform status](Docs/PlatformStatus.md).

## Sample games

Three complete games made with the engine live in `Samples/` (open the `.cqproj` in the editor and press Play):

| | |
|---|---|
| ![Tetris](Resources/EngineImages/Samples/Tetris.png) | **[Tetris](Samples/Tetris/README.md)**: modern Tetris with hold, ghost piece, T-spins and combos. |
| ![Parkour](Resources/EngineImages/Samples/Parkour.png) | **[Parkour](Samples/Parkour/README.md)**: a first-person time trial with 24 levels. |
| ![Ember Trail](Resources/EngineImages/Samples/EmberTrail.png) | **[Ember Trail](Samples/EmberTrail/README.md)**: a 2D pixel-art platformer with six levels. |

## Requirements

- CMake 3.20+ and a C++23 compiler (GCC 13+, Clang 17+, MSVC 2022)
- A GPU with OpenGL 4.6, Vulkan 1.2+, Direct3D 11 or Direct3D 12
- Linux: X11/Wayland development packages
- Optional: Python, a JDK or a .NET SDK, to use those script languages

## Building from Source

<details>
<summary>Linux</summary>

```bash
# Dependencies (Fedora)
sudo dnf install cmake gcc-c++ mesa-libGL-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel \
    wayland-devel libxkbcommon-devel

git clone https://github.com/conquerorsengine/conqueror.git
cd conqueror
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

</details>

<details>
<summary>macOS</summary>

```bash
brew install cmake ninja
git clone https://github.com/conquerorsengine/conqueror.git
cd conqueror
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The macOS port is still being finished. It is built and tested in CI on Apple Silicon.

</details>

<details>
<summary>Windows</summary>

```bash
git clone https://github.com/conquerorsengine/conqueror.git
cd conqueror
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Use Visual Studio 2022, or Ninja with MSVC or MinGW.

</details>

<details>
<summary>FreeBSD</summary>

```bash
pkg install cmake ninja pkgconf python3 xorgproto libX11 libXrandr libXinerama libXcursor libXi libXext \
    libxkbcommon wayland wayland-protocols evdev-proto gtk3
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

</details>

CMake options, running the editor and the project structure: [Building from source](Docs/BuildingFromSource.md).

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
