# Objects & Components
<!-- icon: objects | summary: GameObjects, the Transform, parents and children, adding and removing components, tags, layers, Static. -->

Everything in a scene is a **GameObject** (an entity). A GameObject is a name, a **Transform** and the **components** you add to
it: a Mesh Renderer draws a model, a Rigidbody makes it fall, a Light lights the scene, a script adds your own behaviour.

## Creating GameObjects

- The Hierarchy's **+** menu, the **GameObject** menu and the ribbon's **Insert** and **Shape** buttons list every built-in object:
  3D objects (cube, sphere, plane, cylinder, terrain, tree, boards), 2D objects (sprites, tilemaps, the 2D camera), effects, lights,
  audio, UI, AI, cameras and more. The full list is generated from the engine: [Create Menu](../Reference/CreateMenu.md).
- Type in the menu's search box to filter every entry (Enter creates the first result).
- Click an entry to create it at the world origin, or drag it into the Scene view to place it on the surface under the cursor.
- **Create Empty** makes a GameObject with only a Transform, useful as a parent or a group.
- Right-click a GameObject in the Hierarchy and choose **Create Child** to create the new object under it.

## The Inspector header

Select a GameObject to see it in the Inspector:

| Field | What it does |
|-------|--------------|
| Active checkbox and name | Turns the object (and its children) off, renames it |
| Static | Marks objects that never move; static objects are baked into the lightmaps |
| Tag | A label scripts can search for (`FindEntityByTag`, `FindEntitiesWithTag`); add your own tags in Project Settings > Tags & Layers |
| Layer | The object's layer, used by layer masks (for example the physics collision rules in Project Settings) |

## Transform

Every GameObject has a **Transform**: Position, Rotation (degrees) and Scale, relative to its parent. Edit the numbers in the
Inspector or use the [Scene View](03-SceneView.md) tools (W move, E rotate, R scale).

## Parents and children

Drag a GameObject onto another in the Hierarchy to make it a child: a child moves, rotates and scales with its parent. Drop it on
the empty area of the Hierarchy, or right-click it and choose **Unparent**, to make it a top-level object again.

## Components

- **Add Component** at the bottom of the Inspector opens the component list by category (Animation, Audio, Mesh, Physics,
  Physics 2D, Rendering, Scripts, AI & Navigation, UI, 2D ...). Its search box filters every component; **New Script** creates a
  new script and adds it.
- A component that needs another one adds it for you.
- Every component header has a menu (the three dots, or right-click): **Remove component**, and on prefab instances **Reset to
  Default** for a field you overrode.
- Every component field and its default value: [Components](../Reference/Components.md).

## Scripts as components

A script is a component too: drag a script file from the Content Browser onto a GameObject, or choose it under Add Component >
Scripts. Its public fields appear in the Inspector. See [Scripting](06-Scripting.md).

## Undo

Every change in the Inspector, the Hierarchy and the Scene view can be undone with Ctrl+Z and redone with Ctrl+Y.

## Fields and defaults

Every field of these components with the value a new component starts with.

### Transform

| Field | Default |
|-------|---------|
| Position | 0 0 0 |
| Rotation | 0 0 0 |
| Scale | 1 1 1 |

### Remote Transform

Godot RemoteTransform: pushes this object's position / rotation / scale to another object every frame without parenting it (e.g. a camera that follows a moving platform but not its rotation).

| Field | Default |
|-------|---------|
| Target | 0 |
| Use Global Coordinates | true |
| Update Position | true |
| Update Rotation | true |
| Update Scale | true |


## Related

- [Prefabs & Scenes](05-PrefabsAndScenes.md): reusing objects and organising levels.
- [Create Menu](../Reference/CreateMenu.md) and [Components](../Reference/Components.md): the generated reference.
