# Physics
<!-- icon: physics | summary: Rigidbodies, colliders, joints, characters, 2D physics, queries (Raycast ...), Jolt and MuJoCo, the physics settings. -->

## Bodies and colliders

- Add a **Rigidbody** and a collider to make an object fall and collide. A collider without a Rigidbody is static scenery
  (walls, floors).
- 3D colliders: **Box**, **Sphere**, **Capsule**, **Mesh**, **Terrain** and **Wheel Collider**. Colliders on children combine into
  their parent's body.
- The ribbon's **Physics** group has two shortcuts: **Physics** adds a dynamic rigidbody and a collider to the selection, **Anchor**
  makes the selection static.
- A trigger collider (Is Trigger) does not block anything; it reports objects that enter and leave it.

## Joints

**Fixed**, **Hinge**, **Ball**, **Slider**, **Spring**, **Character** and **Configurable Joint** connect two bodies. Every field is
listed in [Components](../Reference/Components.md).

## Characters

The **Character Controller** moves a capsule that slides along walls and climbs steps, without being pushed around like a
rigidbody: the usual choice for players and NPCs.

## 2D physics

2D games use **Rigidbody 2D** with **Box**, **Circle**, **Capsule**, **Polygon**, **Edge** and **Composite Collider 2D**, the
**Character Body 2D**, the 2D joints (**Distance**, **Fixed**, **Friction**, **Hinge**, **Relative**, **Slider**, **Spring**,
**Target**, **Wheel Joint 2D**) and the effectors (**Platform** for one-way platforms, **Buoyancy** for water, **Point** and
**Surface Effector 2D**, **Constant Force 2D**). **Tilemap Collider 2D** turns solid tiles into collision.

## Collision events in scripts

`OnCollisionEnter / Stay / Exit` and `OnTriggerEnter / Exit` (2D: `...2D`) are called with the other object and its name.
See [Scripting](06-Scripting.md).

## Queries

| Function | Returns |
|----------|---------|
| `Raycast(ox, oy, oz, dx, dy, dz, maxDistance = 1000, layerMask = -1, ignoreSelf = false)` | The closest hit `{entity, name, point, normal, distance, isTrigger}` or null |
| `SphereCast(ox, oy, oz, radius, dx, dy, dz, maxDistance = 1000, layerMask = -1, ignoreSelf = false)` | The first hit of a swept sphere or null |
| `OverlapSphere(x, y, z, radius, layerMask = -1)` | The objects whose colliders overlap a sphere |
| `Raycast2D(ox, oy, dx, dy, maxDistance = 1000, layerMask = -1, ignoreSelf = false)` | The closest 2D hit `{entity, name, point, normal, distance}` or null |

```
var p = GetPosition();
var hit = Raycast(p.x, p.y, p.z, 0, -1, 0, 10);
if (hit != null) { print(hit.name, hit.distance); }
```

The whole list is in the [Scripting API](../Reference/ScriptingAPI.md) (Physics category).

## Physics engines and settings

**Project Settings > Physics**:

| Setting | What it does |
|---------|--------------|
| 3D Physics Engine | **Jolt** (default): fast game physics (characters, joints, triggers). **MuJoCo**: DeepMind's high-accuracy multi-body dynamics, loaded at runtime. Both use the same components |
| MuJoCo Library, Integrator, Solver Iterations, Internal Step Scale | MuJoCo: where its library is, its numerical integrator, solver iterations and internal sub-steps per physics step |
| Gravity | The gravity vector |
| Fixed Timestep | Seconds per physics step (FixedUpdate runs this often); **Physics Rate** shows the resulting steps per second |
| Max Sub Steps | The most fixed steps one frame may run (a slow frame cannot snowball into slower and slower frames) |
| Interpolation | Draws bodies between physics steps so motion looks smooth at any frame rate |
| Auto Sync Transforms | Moving a Transform from a script moves its body at once (otherwise at the next step) |
| Queries Hit Triggers | Whether Raycast and the other queries also hit trigger colliders |
| Velocity / Position Iterations | Jolt's solver: more iterations make stacks and joints stiffer and cost more |
| Collision Steps | Sub-steps per fixed step for fast-moving bodies |
| Sleep Threshold | Bodies slower than this go to sleep (cost nothing until something touches them) |
| Friction, Bounciness | The default surface material of colliders without a Rigidbody |
| Layer Collision Matrix | Which layers collide with which |

**Project Settings > Time** has the game's **Fixed Timestep**, **Time Scale** (slow motion / fast forward) and **Maximum Delta
Time** (the longest frame the game simulates at once).

## Debugging

**Debug > Visible Collision Shapes** draws every collider in the Game view while playing; in the Scene view, the view options
**Selected Colliders & Joints** and **All Colliders** show them while editing.

## Related

- [Components](../Reference/Components.md): every physics component field.
- [2D, Tilemaps & Grids](19-2DAndTilemaps.md)
