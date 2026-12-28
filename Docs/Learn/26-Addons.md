# Addons
<!-- icon: addons | summary: Installing addons from the catalog, the Addon Manager, writing your own addon: the manifest, editor scripts with menus / tool buttons / panels, components and prefabs. -->

An addon is a folder with an `addon.yaml` manifest. It can add menu items, buttons on the ribbon's **ADDONS** tab, editor panels,
script components (Add Component > Addons) and prefabs that can be placed in the scene.

- **Catalog**: the addons that come with the engine (`Resources/Addons`, 65 addons, listed in [The catalog](#the-catalog)).
- **Installed**: the addons copied into the project's `Packages` folder (they are part of the project and go into version control).

## Installing

- **Window > Addon Manager** (or the ribbon's **Addons**): **Installed** and **Catalog** lists, the details of the selected addon
  (what it contributes, its messages, its contents), **Install**, **Update**, **Uninstall**, **Edit Script**, **Folder** and
  **Reload**. A disabled addon loads none of its tools, panels or menu items.
- The **Claude Code** addon adds a card to the first page of the AI Assistant and a group to its model list: the panel works with the
  `claude` program on your computer, without an API key.
- The Hub's **Addons** page installs catalog addons into a project without opening the editor. Dependencies are installed too.

## Writing an addon

**Create** in the Addon Manager makes a template addon under `Packages` (a manifest and a sample editor script).

### The manifest (`addon.yaml`)

```yaml
Id: mystudio.quick-tools
Name: Quick Tools
Version: 1.0.0
Author: My Studio
Description: Handy level design buttons.
Category: Level Design
Icon: grip                      # Font Awesome icon name
Tags: [editor, level-design]
Editor: Editor/QuickTools.cqs   # the editor script
Components:                     # game scripts: Add Component > Addons
  - Scripts/AmbientZone.cqs
Inserts:                        # prefabs placed from the editor
  - Name: Wind Zone (Audio)
    Icon: wind
    Prefab: Prefabs/WindZoneAudio.cqprefab
    Tooltip: 20 m box that plays a wind loop inside
Dependencies: []                # addon ids installed first
```

### The editor script

The editor script runs in the editor. `OnLoad()` registers its tools:

```cqs
using nativebridge;

script QuickTools : ConquerorScript
{
    func OnLoad()
    {
        EditorAddMenuItem("Quick/Center Selection", "Center");
        EditorAddToolButton("Center", "crosshairs", "Center", "Move the selection to the origin");
        EditorAddPanel("Quick Tools", "DrawPanel");
    }

    func Center()
    {
        foreach (var e in EditorGetSelection()) { EntitySetPosition(e, 0, 0, 0); }
    }

    func DrawPanel()
    {
        if (GuiButton("Center the selection", -1)) { EditorRunUndoable("Center", "Center"); }
    }
}
```

| Function | What it does |
|----------|--------------|
| `EditorAddMenuItem("Category/Item", "Method")` | An item under the Addons menu (undoable) |
| `EditorAddToolButton(label, icon, "Method", tooltip)` | A button on the ADDONS ribbon tab |
| `EditorAddPanel(title, "DrawMethod", open)` | A dockable panel drawn with the `Gui*` functions (`GuiButton`, `GuiCheckbox`, `GuiCombo`, `GuiDragFloat`, `GuiColor`, `GuiHeader` ...) |
| `EditorGetSelection()`, `EditorSetSelection(...)`, `EditorFocus(entity)` | The selection |
| `EditorRunUndoable(label, "Method")` | Runs Method as one undo step |
| `EditorGetCameraTarget()`, `EditorGetProjectPath()`, `EditorGetAddonPath()`, `EditorNotify(message)` | Context and messages |

### Sharing

Right-click the addon folder in the Content Browser and choose **Export As Addon Package...**: it writes a `.cqpackage` file.
Others import it with **Import Package > Custom Package...**. (**Create Addon Package...** in the same menu makes a new template
addon, like **Create** in the Addon Manager.)

The full list of editor functions: [Scripting API](../Reference/ScriptingAPI.md#editor) (Editor, Editor GUI).

## The catalog

The addons that come with the engine, by category. The id in the first column is what goes into `Dependencies` of your own addon.

### 2D

| Addon | Id | What it does |
|-------|----|--------------|
| 2D Parallax Background | `parallax-2d` | Depth for 2D games: background layers that follow the camera at different rates, repeat endlessly in both directions, can auto-scroll (clouds, menu screens) and snap to pixels. Includes a three-layer sky, mountains and hills background. |

### AI

| Addon | Id | What it does |
|-------|----|--------------|
| Behavior Tree | `behavior-tree` | Behavior trees written as indented text: selector, sequence, parallel, inverter, succeeder, repeat, cooldown and wait nodes; leaves call condition / action methods of your own script, which return success, failure or running. Trees are ticked at a configurable rate and the active path is shown for debugging. Includes a guard example. |
| Claude Code | `claude-code` | Adds your installed Claude Code to the AI panel's model list. It runs your own, unmodified claude program with your own Claude sign-in and subscription (usage is billed to your Claude account, not through Conqueror). Claude Code edits the open scene through the editor's local MCP server. Requires Claude Code to be installed and signed in (run claude once in a terminal). |
| Enemy AI | `enemy-ai` | Ready-made melee enemy brain: patrols a path, spots the player with a view cone and line of sight, chases on the NavMesh, attacks in range with a cooldown, searches the last known position when it loses sight and returns to its route. Works with a NavMesh Agent or, without one, by walking straight on a Character Controller. |
| Flocking (Boids) | `flocking` | Schools of fish, flocks of birds and swarms: a flock manager spawns boids from a template and steers them with separation, alignment and cohesion inside a bounding box, avoids obstacles with look-ahead rays, can follow a target and keeps every boid facing its velocity. A spatial grid keeps a few hundred boids cheap. |
| Companion Follower | `follower` | Pets, squad mates and escorts that follow a target: keep a comfortable distance and side offset, run to catch up when far behind, teleport back when hopelessly lost, wander a little when idle and face the target. Uses the NavMesh when the object has a NavMesh Agent, otherwise walks directly (Character Controller or transform). |
| Finite State Machine | `state-machine` | A tiny, reusable state machine for any object: write Enter_X / Update_X / Exit_X methods in your own script and switch with ChangeState("X"). Tracks the previous state and the time spent in the current one, supports timed transitions and logs changes when debugging. Includes a traffic light example. |
| Turret | `turret` | Automatic defense turret: picks the nearest visible target with a tag inside its range, turns its head and barrel with limited speed and pitch, leads moving targets, fires hitscan bursts or projectiles once the aim is close enough, and idles with a scanning sweep when nothing is around. |
| Vision Sensor | `vision-sensor` | Perception for AI and security systems: a view cone with range, angle and line of sight that tracks every visible object with a given tag, sends OnTargetSeen / OnTargetLost messages, exposes the closest target and can drive an alarm light. Includes a sweeping security camera prefab. |
| Waypoint Patrol | `waypoint-patrol` | Move anything along a route of waypoints without a NavMesh: guards, trains, drones, moving hazards. Loop, ping-pong or random order, per-waypoint waits, smooth turning toward the next point, constant or eased speed, ground following for walkers and a route preview drawn while playing. |

### Analysis

| Addon | Id | What it does |
|-------|----|--------------|
| Scene Stats | `scene-stats` | A live overview of the open scene: object counts per kind (meshes, lights, physics, scripts, UI, particles), heaviest hierarchies and one-click "select all of this kind". |

### Animation

| Addon | Id | What it does |
|-------|----|--------------|
| Simple Motion | `simple-motion` | Small drop-on behaviours that bring a scene to life without animation clips: oscillate along an axis, pulse the scale, orbit around a point or object, cycle colors, blink, look at a target and wobble. Each has amplitude, speed and phase so many objects can move out of sync. |

### Audio

| Addon | Id | What it does |
|-------|----|--------------|
| Ambient Audio Zones | `audio-zones` | Place ambience in the level: box or sphere zones fade their looping sound in when the listener (the main camera or the player) enters and out when it leaves, with a soft border and an optional mixer snapshot (for example muffled audio in caves). Includes wind, stream and machine hum loops. |
| Footsteps | `footsteps` | Surface-aware footstep sounds for any character: steps are timed by the distance actually walked (faster when running), the surface under the feet picks the sound set (stone, grass, metal, wood by tag or name), with random pitch and volume and a landing thud after falls. Includes 13 step sounds and a landing sound. |
| Music Manager | `music-manager` | Background music with smooth crossfades: a playlist played in order or shuffled, Next / Previous / Play / Stop / PlayTrack from code, a music volume saved in player prefs, and an optional pause duck. Two internal sources crossfade so there is never a gap or a click. Includes three short ambient loops. |

### Camera

| Addon | Id | What it does |
|-------|----|--------------|
| 2D Camera Follow | `camera-follow-2d` | Smooth 2D follow camera with a dead zone, look-ahead in the direction of travel, vertical lag for platformers, level bounds that keep the view inside the map, and optional pixel snapping. Works with orthographic cameras of any size. |
| Camera Shake | `camera-shake` | Trauma based camera shake with smooth Perlin noise: call Shake(amount) from any script (SendMessage or InvokeMethod), or let explosions shake every camera nearby with ShakeAt(x, y, z, amount, radius). Position and rotation shake, decay and frequency are configurable and the camera always returns exactly to its rest pose. |
| Orbit Camera | `orbit-camera` | Model-viewer / strategy style camera that orbits a target entity or point: drag with the right (or left) mouse button to rotate, middle mouse to pan, wheel to zoom, with inertia, pitch and distance limits, optional idle auto-rotation and focusing on any entity. |

### Characters

| Addon | Id | What it does |
|-------|----|--------------|
| First Person Controller | `first-person-controller` | Ready-to-play first person character: WASD movement with acceleration, mouse look with pitch clamp, sprint, crouch, jump with a configurable height, air control, head bob and cursor locking. Drop the "FPS Player" prefab into a scene with a floor and press Play. |
| Grappling Hook | `grappling-hook` | Fire a hook where you look and get pulled to it: works with the First Person Controller or any Character Controller / Rigidbody, draws the rope with a Line Renderer, has a maximum range, an optional "Grapple" tag filter, release on arrival, on jump or on a second click, and fire / attach sounds. |
| 2D Platformer Controller | `platformer-2d-controller` | Responsive 2D platformer movement for a Rigidbody 2D: acceleration and braking, coyote time, jump buffering, variable jump height, optional double jump, faster falling with a terminal speed and sprite flipping. Includes a player and a platform prefab. |
| Third Person Controller | `third-person-controller` | Third person character with an orbit follow camera. Movement is relative to the camera, the character turns smoothly toward where it walks, sprints and jumps. The camera orbits with the mouse, zooms with the wheel and pulls in when a wall is between it and the player. |
| Top Down Controller | `top-down-controller` | Twin-stick style top down movement for 3D (Character Controller) and 2D (Rigidbody 2D): 8-way movement with smoothing, face the movement direction or the mouse cursor, and a dash with cooldown. Comes with a follow camera that keeps a fixed angle above the player. |
| Vehicle Controller | `vehicle-controller` | Arcade-to-sim car driving on Wheel Colliders: throttle, brake and reverse, speed-sensitive steering, handbrake, rear/front/all wheel drive, top speed limit and downforce. Includes a four wheel car prefab and a smooth chase camera. |

### Effects

| Addon | Id | What it does |
|-------|----|--------------|
| Laser Beam | `laser-beam` | Laser emitters for puzzles and hazards: the beam is cast forward and stops at the first obstacle, bounces off objects tagged "Mirror", damages anything with Health it touches, pulses its width, sparks where it hits and can blink on a timer. Receivers can react to being hit (OnLaserHit) for laser puzzle doors. |
| VFX Pack | `vfx-pack` | Drag-and-drop particle effects: campfire with flickering light, smoke column, sparks, explosion with flash light and debris, magic aura, dust puff and a waterfall mist. One-shot effects remove themselves when finished, and VFX.Spawn("Explosion", x, y, z) plays any of them from code. |

### Environment

| Addon | Id | What it does |
|-------|----|--------------|
| Day / Night Cycle | `day-night-cycle` | A sun that moves across the sky in real time: drives a Directional Light's angle, color and intensity through dawn, noon, dusk and night. Includes a Time of Day preview panel for the editor and a ready-made "Sun" prefab. |
| Weather System | `weather-system` | Dynamic weather around the camera: clear, cloudy, rain, storm, snow and fog presets with smooth transitions of particle rates, fog density and sun intensity, lightning flashes with random intervals during storms and an optional automatic cycle. Rain and snow follow the active camera so the effect is always around the player. |

### Gameplay

| Addon | Id | What it does |
|-------|----|--------------|
| Checkpoints & Respawn | `checkpoints` | Classic checkpoint flow: flags that light up when reached and become the respawn point, kill zones (lava, pits) that send the player back, a fall-height safety net, respawn with a short fade-out delay and a death counter. Works with characters and rigidbodies. |
| Collectibles & Score | `collectibles` | Coins, gems and other pickups that spin, bob, magnetize toward the player and add to a score with a particle burst. The Score Manager keeps the score and a saved high score and shows them on a canvas text; combos multiply points when pickups are chained quickly. |
| Dialogue System | `dialogue-system` | Branching conversations written as plain text: speaker lines, labels, choices with up to three answers, jumps and an end marker. A ready dialogue box shows the speaker and types the line out character by character; NPC triggers start a conversation on contact or with a key. |
| Health & Damage | `health-system` | Health for anything that can be hurt: damage and healing, regeneration after a delay, invulnerability frames, death with optional destroy or respawn, and messages other scripts can react to (OnDamaged, OnHealed, OnDeath). Includes damage / heal zones and a world-space health bar that faces the camera. |
| Hex Board Kit | `hex-board-kit` | Everything for hex strategy and board games: one-click procedural island boards (water, sand, grass, hills, cliffs), a board generator component that builds a new map every play, and a click-to-move Hex Unit that walks A* paths over walkable tiles. |
| Interaction System | `interaction-system` | "Press E to ..." interactions: the player looks at (or stands near) interactable objects, a prompt shows what will happen, and pressing E triggers it. Comes with hinged doors that swing open smoothly (optionally locked behind an inventory key), levers that switch other objects on and off (moving platforms, lights, anything with Activate / Deactivate) and sound effects. |
| Inventory System | `inventory-system` | Slot based inventory with stacking: add, remove, count and query items from any script, a capacity limit with overflow handling, pickups that fly into the inventory of whoever touches them, a simple on-screen item list and save/load through player prefs (JSON). |
| Moving Platforms | `moving-platforms` | Platforms that travel between waypoints (ping-pong, loop or one-shot) with eased starts and stops, wait times and an activation switch. Characters and props standing on top ride along. Waypoints are the children of a path object, or a simple offset from the start. |
| Quest System | `quest-system` | Quests with counted objectives: givers hand them out, objectives report progress when you reach a place, collect an item or defeat a target, and a tracker text lists the active quests with their progress. Quests can chain (start the next one on completion) and every change is broadcast so other scripts can react (OnQuestStarted / OnQuestCompleted). |
| Save System | `save-system` | Save slots for your game state: every object marked Saveable stores its transform, active state and chosen script fields; global values (score, checkpoints...) can be included too. Quick save / quick load keys, autosave on an interval and slot metadata (time, scene). Files are JSON in the player's persistent data folder. |
| Teleporters | `teleporters` | Linked teleport pads: step into one and come out of its partner, facing the partner's direction, with velocity kept or reset, a tag filter, cooldowns that prevent ping-ponging, one-way pads and an optional particle burst on arrival. |
| Wave Spawner | `wave-spawner` | Survival / tower-defense style waves: each wave spawns more enemies than the last from random spawn points, the next wave starts after all enemies are defeated and a short break, with a wave counter, enemies-left text, a wave limit and OnWaveStarted / OnWaveCleared / OnAllWavesCleared messages for your game logic. |
| Weapon System | `weapon-system` | Hitscan and projectile weapons with fire rate, semi/full auto, magazines, reserve ammo and timed reloads, spread, impact force on rigidbodies, muzzle flash and impact particles. Damage is delivered through the Health component's "Damage" message, so any script can react. Projectiles sweep each frame so fast shots never pass through thin walls. |

### Level Design

| Addon | Id | What it does |
|-------|----|--------------|
| Array Tool | `array-tool` | Duplicate the selection in patterns: linear rows with an offset step, 2D or 3D grids with spacing, and radial rings around a center that can face outward. Results are grouped under one parent and the whole operation is a single undo step. |
| Foliage Painter | `foliage-painter` | Scatter trees, rocks and grass over a surface in the editor: pick one or more template objects, choose count, radius and spacing, and the painter drops copies onto the ground below with random rotation and scale, optional alignment to the surface and a slope limit. Every scatter is grouped and undoable; "Clear Last" removes the previous batch. |
| Maze Generator | `maze-generator` | Perfect mazes of any size with a seed: recursive-backtracker generation, configurable cell size, wall height and thickness, an entrance and an exit, optional floor and the solution path length. Build mazes in the editor from the menu (undoable) or at runtime with the Maze Generator component for procedural levels. |
| Quick Tools | `quick-tools` | Level design helpers for the selection: drop to ground, random rotation and scale, scatter copies, distribute in a row, align and group. Every action is a single undo step. |
| Snap To Surface | `snap-to-surface` | Precise placement for level design: drop the selection onto whatever is below it (bottom of the object touches the surface, not just y = 0), optionally tilt it to the surface normal, snap positions to a grid and rotations to 15 or 90 degree steps. Each action is one undo step. |

### Performance

| Addon | Id | What it does |
|-------|----|--------------|
| Object Pool | `object-pool` | Reuse objects instead of creating and destroying them: pre-warmed pools per prefab with optional growth and a hard cap, Spawn / Despawn from any script, automatic return after a lifetime, and OnSpawned / OnDespawned messages so pooled objects can reset themselves. |

### Physics

| Addon | Id | What it does |
|-------|----|--------------|
| Destructible Objects | `destructibles` | Crates, barrels and walls that break: shatter into physics fragments when their health runs out (works with weapons through the Damage message) or when hit hard enough, push the pieces outward with an explosion force, optionally drop a loot prefab and clean up the debris after a while with a shrink-out. |
| Water & Buoyancy | `water-buoyancy` | Floating physics for boats, crates and ragdolls: water volumes with gentle animated waves, buoyancy sampled at several points so objects bob and tilt naturally, water drag and angular damping, splash particles when something hits the surface and an underwater flag for gameplay or audio effects. |

### Productivity

| Addon | Id | What it does |
|-------|----|--------------|
| Batch Rename | `batch-rename` | Rename many objects at once: numbered names with padding (Crate_01, Crate_02 ...) in selection, hierarchy or position order, find and replace, prefixes and suffixes, and case changes. A live preview lists the new names before you apply; every rename is one undo step. |
| Measure Tool | `measure-tool` | Measure the level while you build: distance and per-axis offset between two selected objects, the size of one object's bounds, the total path length through a selection in order, and the angle between three points — drawn as lines in the scene view. |
| Replace With Prefab | `replace-with-prefab` | Swap placeholder blocks for finished assets: replace every selected object with an instance of a prefab (or with copies of the first selected object), keeping position, rotation, optionally scale, parent and name. One undo step for the whole swap. |
| Scene Cleanup | `scene-cleanup` | Scene health check: finds empty objects with no components or children, objects with zero scale, scripts whose files are missing, duplicate names and objects lost far away from the origin. Select any category in one click and delete empty leftovers as a single undo step. |
| Selection Sets | `selection-sets` | Save the current selection under a name and bring it back with one click, even after reopening the project: sets are stored by persistent object ids per scene, survive renames, and can be added to, subtracted from or isolated (hide everything else). |

### Rendering

| Addon | Id | What it does |
|-------|----|--------------|
| Lighting Presets | `lighting-presets` | Instant lighting moods for the whole scene: Day, Golden Hour, Sunset, Night, Overcast, Studio and Interior. Each preset sets the sun direction, color and intensity, ambient light, sky exposure, fog and exposure together (creating a sun if the scene has none). Use the panel in the editor (undoable) or switch moods during play with the Lighting Preset component. |
| Post FX Presets | `post-fx-presets` | One-click looks for the post processing stack: Cinematic, Noir, Vintage, Dreamy, Horror, Vivid, Cold, Warm and Retro. Apply them to the scene from the toolbar or the panel (undoable), or switch and blend between them at runtime with the Post FX Preset component. |

### UI

| Addon | Id | What it does |
|-------|----|--------------|
| Countdown & Stopwatch | `countdown-timer` | Level timers for races, bombs and speedruns: count down from a time or count up as a stopwatch, mm:ss or mm:ss.cc display on a canvas text, warning color for the last seconds, pause / resume / add time from scripts, best time saved per level and an OnTimerFinished message (optionally reloading the scene). |
| Floating Text & Damage Numbers | `floating-text` | Pop-up 3D text that rises, scales and fades while facing the camera: damage numbers that appear automatically above anything with Health (red for damage, green for healing, bigger for critical hits), plus a spawner to show any message in the world from code. |
| FPS Counter | `fps-counter` | On-screen performance readout for builds and testing: average FPS and frame time over a short window, the worst frame, color coded against a target frame rate, toggled with F3. |
| HUD Kit | `hud-kit` | Game HUD that wires itself up: a health bar and number read from the player's Health, ammo and reserve from the active Weapon, the score, a crosshair, a red damage flash when the player gets hurt and a low-health pulse. Rename the bound objects in the inspector to use it with your own player and weapon. |
| Main Menu | `main-menu` | A complete start screen: title, Play / Settings / Quit buttons with keyboard and gamepad navigation, a settings page with master volume, bloom, shadows and vsync-friendly options that are saved to player prefs and restored on the next launch, and a fade into the first level. |
| Pause Menu | `pause-menu` | Drop-in pause screen: Escape (or the gamepad Start button) freezes the game with time scale zero, darkens the view and shows Resume / Restart / Main Menu buttons; the cursor is released while paused and restored afterwards. Other scripts get OnPause / OnResume. |
| Radar Minimap | `radar-minimap` | Circular radar in the corner of the screen: the player sits in the middle, tagged objects (enemies, pickups, objectives) appear as colored blips, the map can rotate with the player's heading, far targets stick to the rim and blips are pooled so hundreds of objects stay cheap. |
| Toast Notifications | `toast-notifications` | Stacked on-screen notifications for pickups, achievements in your own game, hints and warnings: Show("Message", seconds, kind) from any script or broadcast "Toast". Toasts slide in, stay, fade out and the stack reflows; info, success, warning and error colors. |
| Objective Markers | `world-markers` | Screen-space markers that point at objects in the world: an icon follows the target on screen with its distance in meters, sticks to the screen edge with an arrow when the target is off screen or behind the camera, and fades when you get close. One marker per target, set the target by name. |

## Related

- [Scripting](06-Scripting.md)
