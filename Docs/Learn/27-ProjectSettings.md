# Project Settings
<!-- icon: settings | summary: Every page of Project Settings: Player, Quality, Graphics, Input, Physics, Time, Tags & Layers, Localization, Autoload, Version Control, XR and more. -->

**Window > Project Settings** holds the settings of the whole project (saved in the project file). The pages:

| Page | Settings |
|------|----------|
| General | Target Platform (the platform the Build button makes the game for), the project folder and file |
| Player | **Identity**: Company Name, Product Name, Version, Default Icon. **Resolution and Presentation**: Fullscreen Mode, Default Width / Height, Resizable Window, Run In Background, VSync. **Splash Image**: Show Splash Screen, Show Engine Logo, Draw Mode, Animation, Logo Scale, Engine Logo Duration, your own Logos with a Duration, Background Color / Image. **Other Settings**: Graphics API. **Platform Settings** per platform (for example the Android signing key: file, key alias, password, name or company, validity) |
| Quality | Quality Level, **Rendering** (Anti Aliasing (MSAA), Ambient Occlusion, Bloom, Anisotropic Filtering, LOD Bias, Particle Budget), **Shadows** upper limits (Shadow Resolution, Shadow Cascades, Shadow Distance), **Frame Rate** (Target Frame Rate), **Texture Streaming** (Memory Budget, Renderers Per Frame, Max Level Reduction, Max IO Requests, Add All Cameras) |
| Graphics | New Scene Defaults (Tonemapper, Background), Preloaded Shaders (shader variant collections). Per-scene rendering (sky, fog, shadows, post processing) is in the [Lighting](12-Lighting.md) window |
| Audio | Global Volume, Doppler Factor, Volume Rolloff Scale, Disable Audio ([Audio](15-Audio.md)) |
| Input | Project-wide Actions (Actions Asset) and the Input Map: action maps, actions, **+ Button** / **+ Axis** bindings, Dead Zone, Scale, Hold Time, Player Index; Reset To Engine Defaults ([Input](21-Input.md)) |
| Physics | 3D Physics Engine (Jolt or MuJoCo, MuJoCo Library, Integrator, Solver Iterations, Internal Step Scale), Simulation (Gravity, Fixed Timestep and the resulting Physics Rate, Max Sub Steps, Interpolation, Auto Sync Transforms, Queries Hit Triggers), Solver (Jolt) (Velocity / Position Iterations, Collision Steps, Sleep Threshold), Defaults (Friction, Bounciness), the **Layer Collision Matrix** ([Physics](13-Physics.md)) |
| Physics 2D | Gravity (Box2D, with the same fixed timestep as 3D physics) |
| Navigation | Areas and their costs (a path through an area with cost 3 is used only when it saves 3x the distance), Bake NavMesh ([AI & Navigation](18-AINavigation.md)) |
| Localization | Translations (`.csv` / `.po`), Locale, Fallback, Locale Filter, Remaps (another texture, sound or font per language), Pseudolocalization (Accents, Double Vowels, Fake BiDi, Expansion Ratio, Prefix, Suffix), POT Generation (a `.pot` template with every UI text to translate) |
| Time | Fixed Timestep, Time Scale, Maximum Delta Time |
| Tags & Layers | The project's tags (New Tag) and the open scene's layers (New Layer) |
| Editor | Default Behavior Mode (new scenes start in 2D or 3D), New Scene: Camera + Light, Auto Save (minutes, 0 = off), External Script Editor |
| Script Execution Order | Scripts with a lower number run first (Start, Update, LateUpdate, FixedUpdate; unlisted scripts use 0); Scripting Define Symbols |
| Scripting | Script Runtimes: the script languages of the project |
| Autoload | Prefabs and scripts created when the game starts, before the first scene, in list order ([Prefabs & Scenes](05-PrefabsAndScenes.md)) |
| Version Control | Mode (None, Git or Perforce), Test Connection |
| XR Plug-in Management | Initialize XR on Startup, OpenXR, ARCore (Android), ARKit (iOS), Check Runtime ([XR](23-XR.md)) |

Hover a setting in the editor to see its tooltip.

## Default values

A new project starts with these values for the settings that have their own page.

| Page | Setting | Default |
|------|---------|---------|
| Audio | Global Volume, Doppler Factor, Volume Rolloff Scale | 1, 1, 1 |
| Audio | Disable Audio | off |
| Quality | Quality Level | High (the levels are Low, Medium, High, Ultra and Custom) |
| Quality | Target Frame Rate | 0, which means unlimited (limited only by VSync) |
| Quality | Texture Streaming | off |
| Quality | Texture Streaming: Add All Cameras | on (when off, only cameras with a Streaming Controller and the Scene view stream) |
| Quality | Texture Streaming: Memory Budget | 512 MB for all textures, including those that are not streamed |
| Quality | Texture Streaming: Renderers Per Frame | 512 Mesh Renderers are examined per frame, the rest in the next frames |
| Quality | Texture Streaming: Max Level Reduction | 2 mip levels at most; a texture also starts at this reduction when it loads |
| Quality | Texture Streaming: Max IO Requests | 1024 pending decode requests at the same time |
| Graphics | New Scene Defaults: Tonemapper | Neutral (the others are None, ACES, AgX and Reinhard) |
| Graphics | New Scene Defaults: Background | Procedural sky (the other option is a solid colour) |
| Navigation | Area cost | 1 per area (see the Navigation row above) |
| Editor | Default Behavior Mode | 3D (the other option is 2D) |
| Editor | New Scene: Camera + Light | on |
| Editor | Auto Save | 0 minutes, which means off |
| Script Execution Order | Order | 0 for every script that is not listed |

## Related

- [Platforms](24-Platforms.md): building the game for each platform.
- [Performance](25-Performance.md): Quality settings and their cost.
