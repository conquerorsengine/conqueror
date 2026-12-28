# Editor
<!-- icon: editor | summary: Every panel and the ribbon, viewport navigation, shortcuts, Play mode, prefabs, undo. -->

## Layout

| Panel | Purpose |
|-------|---------|
| Ribbon (top) | HOME / CREATE / PLAY / VIEW / ADDONS tabs: clipboard, transform tools, snapping, insert shapes and lights, play controls, recording. In a narrow window its buttons get narrower, then groups turn into two rows of small icons (the tooltip shows the name) |
| Hierarchy | Entities of the open scene; drag to re-parent, right-click for create / duplicate / delete, search with `t:Type` filters |
| Viewport | The scene camera: Shaded / Wireframe modes, 2D / 3D switch, gizmos, grid, camera settings, Stats overlay |
| Game | What the primary camera sees in play mode; aspect presets, scale, Maximize On Play, mute |
| Inspector | Components of the selected entity (see [Components](../Reference/Components.md)) |
| Content Browser | Project files; create assets, import by drag and drop, double-click to open |
| Console / Log | Engine log, and the console for [console variables](../Reference/ConsoleVariables.md) and commands |
| Lighting | Environment, sky, fog, baked lighting |
| Project Settings | General, Player, Quality, Graphics, Audio, Input, Physics, Physics 2D, Navigation, Localization, Time, Tags & Layers, Editor, Script Execution Order, Scripting, Autoload, Version Control, XR Plug-in Management |

Other windows (Window menu): Animator, Timeline, Shader Graph, Visual Script editor, Code editor, Audio Mixer, Sprite
Editor, Tile Palette, Terrain tools, Profiler (Ctrl+7), AI Assistant, Multiplayer, Build Settings (Ctrl+Shift+B).

## Viewport navigation

The full Scene view guide (tools, Snap, Collide, draw modes, view options, the grid) is [Scene View](03-SceneView.md).

| Input | Action |
|-------|--------|
| Right mouse drag | Orbit around the focal point (3D) / pan (2D) |
| W A S D + Q / E | Move forward, left, back, right, down / up while the Scene view has focus (Shift: 2.5x faster); not while the game runs |
| Alt + left mouse | Orbit (3D) |
| Alt + middle mouse | Pan |
| Alt + right mouse | Zoom |
| Mouse wheel | Zoom |
| F | Frame the selected entity |
| Click | Select (in the Hierarchy: Ctrl+click toggles, Shift+click selects a range) |

## Keyboard shortcuts

| Shortcut | Action |
|----------|--------|
| Ctrl+P | Play / Stop |
| Q / W / E / R | No tool / Move / Rotate / Scale (while a panel other than the Scene view has focus) |
| Ctrl+1 / 2 / 3 / 4 | No tool / Move / Scale / Rotate (also in the Scene view) |
| T / Y | Rect / Universal gizmo |
| X | Gizmo Global / Local |
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Ctrl+C / Ctrl+X / Ctrl+V | Copy / Cut / Paste entities |
| Ctrl+D | Duplicate |
| Ctrl+A | Select all |
| F2 | Rename |
| Delete | Delete selection |
| Ctrl+N / Ctrl+O | New scene / Open scene |
| Ctrl+S / Ctrl+Shift+S | Save / Save As |
| Ctrl+Shift+B | Build Settings |
| Ctrl+6 / Ctrl+7 | Animation window / Profiler |

When the Content Browser has focus, copy / paste / rename / delete apply to files instead of entities. Every shortcut (Content
Browser, code editor, Tile Palette, play mode): [Keyboard Shortcuts](30-Shortcuts.md).

## Play mode

**Play** copies the edit scene and runs it: scripts start, physics simulates, audio plays. **Pause** and **Step** stop
the simulation or advance one frame. **Stop** discards the runtime copy. The Realtime toggle in the Viewport animates
effects (particles, water, sky) in edit mode as well.

## Recording a video

**Record** on the ribbon records the view in front (Viewport or Game); press it again to stop. The arrow beside it opens the settings:

| Setting | Meaning |
|---------|---------|
| Format | MP4, WebM, GIF or a PNG sequence. The video formats need ffmpeg (`Tools/FFmpeg/fetch-ffmpeg` downloads it); without it the Recorder writes a PNG sequence |
| Frame Rate | 24, 30, 60 or 120 pictures per second |
| Quality | 0 to 1: a higher value gives a better picture and a bigger file |
| Output Resolution | The view's size, a preset or a size of your own, for videos and PNG sequences. Another shape is fitted with black bars |
| Resolution Scale | With the view's size: 25 % to 100 % of it |
| Record Audio | The game's sound goes into the video; beside a PNG sequence it is `audio.wav` |
| Max Duration (s) | The recording stops by itself after this time; 0 = no limit |
| Start With Play, Stop With Play | The recording begins when you press Play and ends when you stop |
| Fixed Time Step | The game advances exactly one video frame per picture: smooth even when the computer is too slow. Without sound |

The files are in the project's `Recordings` folder.

## AI Assistant

The **AI** button at the top right opens the panel. Its first page asks which model to connect:

| Card | Meaning |
|------|---------|
| Claude Code | Only with the **Claude Code** addon (Window > Addon Manager > Catalog). The panel runs the `claude` program installed on your computer, with your own Claude sign-in; no API key is needed |
| API key | Your own key from Anthropic (Claude), OpenAI, Google Gemini, OpenRouter or an OpenAI-compatible service (also a local server). Requests go straight to that provider |
| Conqueror subscription | Not available yet |

The list at the top of the chat changes the model and switches between the key's models and the addon's. The choice is kept for the next start.
**Disconnect** leaves the addon and keeps a saved key; with a key in use it deletes the key from this computer.

## Prefabs

Drag an entity from the Hierarchy into the Content Browser to create a `.cqprefab`; drag the prefab into the scene (or
call `Instantiate` from a script) to create instances.

## Creating assets

Right-click in the Content Browser (on an asset or on an empty area) for the project menu, as in Unity's Project window:

- **Search** at the top finds any entry of the menu, including every Create entry (type "mat" to see Material, Material
  Variant, Physics Material ...).
- **Asset Options**: Cut, Copy, Paste, Delete, Rename and Properties as icons (Ctrl+X / Ctrl+C / Ctrl+V, Del, F2, Alt+P).
  Copies keep their import settings (`.meta`) and sprite slicing.
- **Other Options related to asset type**: for images Open in Sprite Editor, Create Material / Tile / Terrain Layer /
  Brush / Sprite Atlas; Create Material Variant, Create Prefab Variant, Open Scene Additive, Create Scene Template From
  Scene, Extract Materials (models), Create *Class* Asset (Data Asset scripts), Edit Asset.
- **Create** holds every asset type in groups: Scene, 2D, Rendering, Shader, Physics, Terrain, Audio, Animation, Timeline,
  Scripting, Data and Input (Folder at the top, Text File at the bottom). The **+▾** button in the Content Browser
  toolbar opens the same Create menu.
- **Open Containing Folder**, **Open**, **Open Scene Additive** (adds the scene's objects under a `[Level]` root; they
  are not saved into the open scene, **Save Level** in that root's Inspector writes them back to their own file and
  **Unload Level** removes them), **Delete**, **Rename**, **Copy Path** (Ctrl+Alt+C).
- **Packages**: View in Addon Manager, Create Addon Package, **Import Package > Custom Package** and **Export Package**
  (`.cqpackage`, a tar.gz of project files: the export window lists the asset with its dependencies, the import window
  marks each file New or Overwrite), Export As Addon Package (addon folders), Import New Asset.
- **Extract Materials** (models): writes the model's materials and embedded textures as `.cqmat` files into a
  `Materials` folder next to the model and remaps the model to them; the model's Inspector lists the remapped materials
  and can switch any of them to another `.cqmat` or back to the embedded one.
- **Find References In Scene** selects the objects that use the asset, **Find References In Project** and
  **Select Dependencies** show the matching files in the Content Browser (Clear returns to the folder).
- **Refresh** (Ctrl+R), **Reimport**, **Reimport All**, **Open Script Project** (External Script Editor or the Code
  Editor), **View in Import Activity Window** (Window > Analysis > Import Activity lists every texture, model, material and audio
  import with its duration and result) and **Properties...** (a floating Inspector for the asset).

Files that appear, change or go outside the editor are noticed within about a second (**Refresh** looks at once). The look runs beside the
frame, and only the assets in view are drawn, so a folder with thousands of files does not slow the editor down.

A new asset is selected and ready to rename; its settings appear in the Inspector.

A Physics Material (`.cqphysmat`) sets friction and bounciness. Drop it on a collider's Material slot (or onto the
object in the Scene view); it replaces the Rigidbody's own friction and restitution.

An Animator Override Controller (`.cqoverride`, Create > Animation) reuses an Animator Controller with other clips, like
Unity's: pick the base **Controller**, set **Clips From** to a model to list its clips, and choose an **Override** for any
clip of the controller (None keeps the original). Put the file in the Animation component's Controller slot; states,
transitions and parameters come from the base controller, which the Animator window opens for editing.

The **Packages** folder is read-only, as in Unity: nothing can be created, pasted, moved, renamed or deleted there (the
Create menu and **+▾** show "Packages are read-only"). Built-in meshes (Packages/Core/Meshes), materials, sprites and
textures are picked from there with the target buttons.

## Undo

Inspector edits, gizmo drags, create / delete and re-parent operations are recorded (Ctrl+Z / Ctrl+Y).

## Localization

**Project Settings > Localization** holds the game's translations (like Godot's TranslationServer and Unity Localization's
string tables):

- **Translations:** CSV files (first row `keys,en,tr,...`, then one key and its translations per row; an optional `?context`
  column, columns starting with `_` are notes) and gettext PO files (one per language, `msgctxt` contexts, `msgid_plural`
  with the file's `Plural-Forms` rule). Drop them on the list or pick them with the target button.
- **Locale / Fallback / Test Locale / Locale Filter:** the game picks the translation closest to the player's language
  (`pt_BR` falls back to `pt`, then to Fallback); Test Locale previews a language in the editor and in Play.
- **Auto Translate:** UI Text, Text Renderer and Dropdown options whose text is a key show its translation and update at
  once when the language changes. Scripts use `Tr(key, context)`, `TrN(key, pluralKey, n)`, `SetLocale(locale)`,
  `GetLocale()` and `GetLoadedLocales()`.
- **Remaps:** another texture, sound or font file for a language (for example a flag or voice lines); applied in the built
  game and while playing in the editor.
- **Pseudolocalization:** accents, doubled vowels, reversed (fake right-to-left) text, `*` override, expansion, prefix and
  suffix, to find untranslated or overflowing texts.
- **Generate POT:** writes a translation template with every UI Text, Text Renderer and Dropdown text in scenes and prefabs
  and every `Tr` / `TrN` call in scripts.

## Autoload and DontDestroyOnLoad

**Project Settings > Autoload** (as in Godot) lists prefabs and scripts that are created when the game starts (Play and the
built game), before the first scene, in list order. They stay when `LoadScene` changes scenes, together with their children,
script state (fields keep their values, `Start` does not run again) and playing sounds. Scripts reach them with
`GetAutoload("Name")` (or `FindEntity("Name")`) and `GetScriptField` / `SetScriptField` / `SendMessage`.

`DontDestroyOnLoad(entity)` does the same for any root object at run time (Unity: it is refused for objects that have a
parent). During Play the Hierarchy shows these objects under a separate **DontDestroyOnLoad** header.
