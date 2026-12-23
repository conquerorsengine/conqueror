# Prefabs & Scenes
<!-- icon: prefab | summary: Prefab assets, instances, overrides, Prefab Mode, scenes, loading scenes, Autoload and DontDestroyOnLoad. -->

## Prefabs

A prefab is a GameObject with its children and components saved as a `.cqprefab` asset, so you can place copies (instances)
of it everywhere and change all of them at once.

### Creating a prefab

- Drag a GameObject from the Hierarchy into the Content Browser, or
- right-click it in the Hierarchy and choose **Create Prefab Asset** (it is saved in `Assets/Prefabs`).

### Placing instances

- Drag the prefab from the Content Browser into the Scene view (it lands on the surface under the cursor) or into the Hierarchy.
- From a script: `Instantiate("Assets/Prefabs/Enemy.cqprefab", x, y, z)` spawns an instance (optionally with a rotation `rx, ry, rz`)
  and returns it; `Instantiate(entity)` clones an object with its children.

The Hierarchy shows the prefab's path under an instance's root.

### Overrides

An instance can differ from its prefab (another position, a changed field, an extra component). Right-click the instance in the
Hierarchy:

| Command | What it does |
|---------|--------------|
| Apply Overrides to Prefab | Writes the instance's changes into the prefab asset: every other instance gets them |
| Revert to Prefab | Throws the instance's changes away |
| Unpack Prefab | Turns the instance into ordinary GameObjects that no longer follow the prefab |

In the Inspector, a field you changed on an instance has **Reset to Default** in its right-click menu (back to the prefab's
value).

### Prefab Mode

Double-click a prefab in the Content Browser to edit it in **Prefab Mode**, like in Unity: the prefab opens alone, the bar above
the Scene view shows the scene and the prefab's name (with * while it has unsaved changes), **Save** writes it (or turn on
**Auto Save**), and the back arrow returns to the scene. Every instance updates.

## Scenes

A scene (`.cqscene`) is one level, menu or world. The project file (`.cqproj`) names the scene the game starts with.

| Action | How |
|--------|-----|
| New scene | Ctrl+N (ribbon: New) |
| Open a scene | Ctrl+O (ribbon: Open), or double-click a `.cqscene` in the Content Browser |
| Save | Ctrl+S; Save As: Ctrl+Shift+S |

### Changing scenes while the game runs

`LoadScene(nameOrIndex)` loads another scene at the end of the frame: a Build Settings index, a scene name (`"Level2"`) or a path
under Assets. It returns false if the scene cannot be loaded; `GetSceneLoadError()` tells why.

### Objects that survive a scene change

- **Project Settings > Autoload** (as in Godot) lists prefabs and scripts created when the game starts (in Play and in the built
  game), before the first scene, in list order. They stay when `LoadScene` changes scenes, with their children, their script
  state (fields keep their values, `Start` does not run again) and playing sounds. Reach them with `GetAutoload("Name")` (or
  `FindEntity("Name")`) and talk to them with `GetScriptField` / `SetScriptField` / `SendMessage`.
- `DontDestroyOnLoad(entity)` keeps any root object alive across `LoadScene` at run time (it is refused for objects that have a
  parent, as in Unity). During Play the Hierarchy shows these objects under a separate **DontDestroyOnLoad** header.

## Related

- [Objects & Components](04-ObjectsAndComponents.md)
- [Scripting](06-Scripting.md): `Instantiate`, `LoadScene` and the rest of the API in the [Scripting API](../Reference/ScriptingAPI.md).
