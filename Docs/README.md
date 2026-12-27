# Conqueror's Engine documentation

## Guides

The guides in `Docs/Learn` are the same pages the Hub shows on its **Learn** page (the Launcher reads them from the `Docs/Learn`
folder next to it). Edit them here; every change to the engine updates the guide that describes it.

| Page | Contents |
|------|----------|
| [Getting started](Learn/01-GettingStarted.md) | Install, the Hub, create or open a project, the project folder, your first scene. |
| [Editor](Learn/02-Editor.md) | Every panel and the ribbon, viewport navigation, shortcuts, Play mode, prefabs, undo. |
| [Scene View](Learn/03-SceneView.md) | Navigate, select, move / rotate / scale, Snap and Collide, place objects, draw modes, view options and the grid. |
| [Objects & Components](Learn/04-ObjectsAndComponents.md) | GameObjects, the Transform, parents and children, adding and removing components, tags, layers, Static. |
| [Prefabs & Scenes](Learn/05-PrefabsAndScenes.md) | Prefab assets, instances, overrides, Prefab Mode, scenes, loading scenes, Autoload and DontDestroyOnLoad. |
| [Scripting](Learn/06-Scripting.md) | The script languages, the script lifecycle, Inspector fields, hot reload, calling the engine. |
| [LuaQ language reference](Learn/07-LuaQ.md) | The LuaQ language: Lua 5.4 + Luau with classes, match, async / await and more. |
| [Native scripting: C, C++, Rust and Zig](Learn/08-NativeScripting.md) | C++, C, Rust and Zig scripts compiled to native libraries. |
| [Visual Scripting & Graphs](Learn/09-VisualScriptingAndGraphs.md) | Visual Scripts (like Blueprints), the Shader Graph and Material Functions, and the graph assets: State Graph, Behavior Tree, Sound Cue, MetaSound, PCG Graph, VFX Graph. |
| [Rendering](Learn/10-Rendering.md) | Graphics backends, the render pipeline, lighting, shadows, post-processing, debugging. |
| [Anti-Aliasing & Upscaling](Learn/11-AntiAliasing.md) | Every anti-aliasing method and upscaler, Temporal Stability, quality modes, sharpness and the TAA debug view. |
| [Lighting](Learn/12-Lighting.md) | The Lighting window: sky, ambient light, fog, shadows, every post effect, lightmaps and probes, setting by setting. |
| [Physics](Learn/13-Physics.md) | Rigidbodies, colliders, joints, characters, 2D physics, queries (Raycast ...), Jolt and MuJoCo, the physics settings. |
| [Animation](Learn/14-Animation.md) | Animation Clips and the Animation window, Animator Controllers (state machines, blend trees), montages, masks, IK, Timeline, the animation script API. |
| [Audio](Learn/15-Audio.md) | Audio Sources and the Listener, 3D sound, the Audio Mixer, music playlists / layers / interactive music, one-shots and the audio script API. |
| [UI](Learn/16-UI.md) | Canvases and UI elements, the UI Editor (like UMG), UI Widgets and UI Documents, layout, navigation, bindings, the UI Debugger and the UI script API. |
| [Particles & Effects](Learn/17-Particles.md) | The Particle System and its presets, Particle System assets, VFX Graph (GPU particles), force fields, wind, trails, lines and the particle script API. |
| [AI & Navigation](Learn/18-AINavigation.md) | NavMesh baking, agents, obstacles, links and modifiers, 2D navigation, Behavior Trees with blackboards, State Graphs, Environment Queries and the AI script API. |
| [2D, Tilemaps & Grids](Learn/19-2DAndTilemaps.md) | Sprites, the 2D view, tilemaps and the Tile Palette, hex / isometric / board grids, grid pathfinding from scripts. |
| [Terrain](Learn/20-Terrain.md) | Creating a terrain, sculpting and painting brushes, texture layers, procedural generation and erosion, heightmaps, trees and foliage. |
| [Input](Learn/21-Input.md) | Keys, mouse and gamepads, the Input Map and Input Actions assets, Player Input for local multiplayer, touch controls, rebinding and the input script API. |
| [Networking](Learn/22-Networking.md) | Multiplayer sessions (host, server, client), network objects, synchronized transforms and variables, RPCs, the Multiplayer window, Steam lobbies. |
| [XR (VR and AR)](Learn/23-XR.md) | OpenXR headsets, the XR Origin and controllers, grabbing and teleporting, the device simulator, ARCore / ARKit for phones and the XR script API. |
| [Platforms and building games](Learn/24-Platforms.md) | Build Settings, every target platform, portable packages, what is tested where. |
| [Performance](Learn/25-Performance.md) | Stats, the Profiler, the Performance Report and Performance Experiments, Idle Hold, and what costs the most. |
| [Addons](Learn/26-Addons.md) | Installing addons from the catalog, the Addon Manager, writing your own addon: the manifest, editor scripts with menus / tool buttons / panels, components and prefabs. |
| [Project Settings](Learn/27-ProjectSettings.md) | Every page of Project Settings: Player, Quality, Graphics, Input, Physics, Time, Tags & Layers, Localization, Autoload, Version Control, XR and more. |
| [Testing and automation](Learn/28-Testing.md) | Driving the editor from scripts, screenshots, pixel checks and the regression workflow. |
| [Android, Android Automotive, AGL and QNX](Learn/29-Automotive.md) | Android Automotive, Automotive Grade Linux, QNX and the OpenGL / GL ES profiles. |
| [Keyboard Shortcuts](Learn/30-Shortcuts.md) | Every editor shortcut in one place: tools, scenes, the Scene view camera, the Content Browser, the code editor, the Tile Palette. |

## More

| Page | Contents |
|------|----------|
| [Features](Features.md) | The full feature list. |
| [Graphics backends](GraphicsBackends.md) | How the OpenGL, Vulkan, Direct3D 11, Direct3D 12 and Metal backends work and how one is selected. |
| [Platform status](PlatformStatus.md) | What is tested where, platform by platform. |
| [Building from source](BuildingFromSource.md) | Requirements, building on Linux, the BSDs and Windows, CMake options, running, the project structure. |
| [Scripting examples](ScriptingExamples.md) | The same small script in every scripting language. |
| [Third-party libraries](ThirdPartyLibraries.md) | The libraries in `External/` and their licenses. |

## Reference (generated from the engine)

These pages are produced by `Tools/Docs/gen_docs.py` from the live registries (see the script header), so they list
exactly what the engine contains:

| Page | Contents |
|------|----------|
| [Components](Reference/Components.md) | Every component with its fields, types and default values |
| [Scripting API](Reference/ScriptingAPI.md) | Every native function callable from scripts, by category |
| [Console variables](Reference/ConsoleVariables.md) | `r.*`, `p.*`, `au.*` ... variables and console commands |
| [Automation commands](Reference/Automation.md) | Commands for automated tests and tooling |
| [Create menu](Reference/CreateMenu.md) | Every entry of the Hierarchy's + menu (GameObject menu) |

To regenerate after changing components, natives, console variables, automation commands or the Create menu:

```sh
printf 'wait 30\ndocs_dump /tmp/cqdocs\nquit\n' > /tmp/docs.txt
CQ_AUTOMATION=/tmp/docs.txt ./build/bin/conquerorsengine <any project>
python3 Tools/Docs/gen_docs.py /tmp/cqdocs
```
