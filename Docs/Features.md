# Features

The full feature list of Conqueror's Engine (the README has the short version).

**Rendering**
- HDR PBR forward renderer with cascaded shadow atlas, image-based lighting (prefiltered environment + L2 irradiance),
  reflection probes, adaptive probe volumes, lightmaps, fog, SSAO, bloom, tonemapping
- Anti-aliasing: FXAA, SMAA (and SMAA T2X), TAA, MSAA, SSAA, CMAA2, MLAA and more (some need vendor OpenGL extensions);
  upscaling: FSR 1, FSR 2.2, NVIDIA Image Scaling, TAAU, Snapdragon GSR 1 and 2, Lanczos, Bilinear and Nearest-Neighbor, plus CAS sharpening
- Each method is selectable only when the GPU can run it (checked on the GPU and its driver); Debug > Rendering > Simulate GPU
  previews the menus for other GPUs and Run Upscaler Self-Test writes a report of every method on this GPU
- DLSS (optional plugin built with NVIDIA's SDK, `Tools/DLSS/fetch-dlss-sdk.sh`), XeSS (Windows, `libxess.dll`) and MetalFX (Metal)
  are connected through OpenGL <-> Vulkan image sharing or the Metal backend, but were **not run on RTX, Intel or Apple GPUs yet**;
  PSSR (PlayStation) is not available; the editor shows the reason next to each method a GPU cannot run
- Batched 2D renderer, sprite sheets and sprite editor, tilemaps (square/hex), text (FreeType), particles, ribbons/trails, terrain
- Shader pipeline: GLSL -> SPIR-V (glslang) -> GLSL / HLSL / MSL (SPIRV-Cross) with a disk cache, plus a Shader Graph editor
- Graphics backends: OpenGL 4.6, Vulkan 1.2/1.3, Direct3D 11, Direct3D 12, Metal (see [Graphics backends](GraphicsBackends.md))

**Editor**
- Docking editor with a ribbon toolbar, Hierarchy (icons, search), Inspector (Add Component, undo/redo), Content Browser,
  Viewport (picking, gizmos, shading/debug views, view cube, stats), Game view (resolution selector), Log + Console terminal,
  Lighting, Project Settings, Build Settings, Profiler, Timeline, Animator, Audio Mixer, Terrain, Tile Palette, Sprite Editor,
  Shader Graph, Visual Scripting, Code Editor (completion and diagnostics for every language), Multiplayer, Addons, AI assistant
- Prefabs (apply/revert/unpack), undo/redo, play mode, screen recorder, project hub (launcher) with templates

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

**Simulation and systems**
- 3D physics: Jolt (default) or MuJoCo (optional runtime) behind one backend interface; character controller, joints, triggers
- 2D physics: Box2D 3 with joints and effectors
- ECS (EnTT), scene serialization (YAML), scene management, timeline (tracks, signals, audio), skeletal animation + animator,
  audio (miniaudio) with a mixer, UI canvas system (buttons, sliders, layout, masks), grid/hex system with A* pathfinding
- Multiplayer (ENet host/server/client, replication, RPCs, network variables), optional Steam (lobbies, P2P) loaded at runtime
- Build pipeline producing a standalone game folder, player settings (window, fullscreen, icon, graphics API)

**Game API and robustness**
- Script access to UI (text, colors, visibility, sliders, clicks, events), particles (play/emit at a point), cameras,
  render settings (fog, shadows, post-processing), the character controller (ground entity, flags), physics queries,
  script-to-script messaging (`SendMessage`, `GetScriptField`/`SetScriptField`, globals) and one-shot / 3D audio (WAV, MP3, OGG, FLAC)
- PlayerPrefs (`PrefsSetInt/Float/String`) and save files in the per-user data folder
- Safe entity destruction from scripts (`OnDestroy`, Unity-order `Awake`/`Start`), gamepad support with the standard layout
- Crash handler (stack trace report + minidump on Windows), editor recovery snapshots and unsaved-changes prompts
