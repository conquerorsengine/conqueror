# Building from source

Requirements, building on Linux, macOS, the BSDs and Windows, the CMake options, running the editor and the project structure.

## Requirements

- CMake 3.20 or newer and a C++23 compiler (GCC 13+, Clang 17+, MSVC 2022)
- A GPU with OpenGL 4.6, Vulkan 1.2+, Direct3D 11 or Direct3D 12
- Linux: X11/Wayland development packages
- Optional: Python 3 development files, a JDK, a .NET SDK (enable those scripting languages); MuJoCo runtime for the MuJoCo physics backend

### Linux

```bash
# Dependencies (Fedora)
sudo dnf install cmake gcc-c++ mesa-libGL-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel \
    wayland-devel libxkbcommon-devel

git clone https://github.com/conquerorsengine/conqueror.git
cd conqueror
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

### macOS

```bash
brew install cmake ninja
git clone https://github.com/conquerorsengine/conqueror.git
cd conqueror
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The macOS port is still being finished. It is built and tested in CI on Apple Silicon (Xcode); it has not been tested on a physical Mac here.

### FreeBSD (and other BSDs)

```bash
pkg install cmake ninja pkgconf python3 xorgproto libX11 libXrandr libXinerama libXcursor libXi libXext \
    libxkbcommon wayland wayland-protocols evdev-proto gtk3
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

`gtk3` is only needed for the editor's file dialogs; `-DCQ_RUNTIME_ONLY=ON` builds just the engine and the player.
Cross-compiling from Linux: `Tools/BSD/freebsd-cross.toolchain.cmake` (clang + an extracted FreeBSD `base.txz`).

### Windows

```bash
git clone https://github.com/conquerorsengine/conqueror.git
cd conqueror
cmake -B build -DCMAKE_BUILD_TYPE=Release          # Visual Studio 2022 or Ninja + MSVC/MinGW
cmake --build build --config Release -j %NUMBER_OF_PROCESSORS%
```

The engine core and ImGui are linked statically on Windows; MinGW builds link the C++ runtime statically, so the game
folder only needs system DLLs (`d3d11`, `d3dcompiler_47`, ...).

### CMake options

| Option | Default | Meaning |
|--------|---------|---------|
| `CQ_ENABLE_VULKAN` | ON | build the Vulkan backend (headers are vendored in `External/Vulkan-Headers`) |
| `CQ_NATIVE_ARCH` | OFF | optimise for this CPU (`-march=native`); default builds target x86-64-v2 so games run on any x64 CPU |
| `CQ_ENABLE_ASAN` | OFF | AddressSanitizer + UBSan for engine/editor code |
| `CQ_LINUX_ENGINE_CORE_STATIC` | OFF | link the engine statically on Linux too |
| `CQ_IMGUI_SHARED` | OFF | build ImGui as a DLL (only needed for a DLL engine on Windows) |
| `CQ_RUNTIME_ONLY` | OFF | build only the engine and the player (embedded / automotive images; always on for Android and QNX) |
| `CQ_DEFAULT_GL_PROFILE` | empty | OpenGL profile used when none is requested, e.g. `es3.2` for embedded Linux |
| `CQ_ENABLE_JOLT` | ON | JoltPhysics 3D physics (off on QNX) |

## Running

```bash
cd build/bin
./conquerorslauncher             # project hub: create/open projects from templates
./conquerorsengine <project-dir>  # editor
./conquerorsruntime <project-dir> # play a project without the editor (built games use this player)
```

Useful command-line options: `--opengl` / `--vulkan` / `--d3d11`, and for multiplayer games `--host`, `--server`,
`--connect <address>`, `--port <n>`.

## Project Structure

```
YourProject/
  Assets/
    Scenes/       - Scene files (.cqscene)
    Scripts/      - .cqs, .luaq, .cs, .py, .java, .cpp, .c, .rs, .zig, .cqgraph
    Prefabs/      - .cqprefab
    Timelines/    - .cqtimeline
    Textures/, Materials/, Models/, Audio/
  Packages/       - Addons installed from the Addon Manager
  Library/        - Editor cache (thumbnail, imports)
  ProjectName.cqproj - Project configuration (player, build, physics settings)
```
