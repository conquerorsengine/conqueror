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

## Fields and defaults

Every field of these components with the value a new component starts with.

### Rigidbody

| Field | Default | Meaning |
|-------|---------|---------|
| Body Type | Dynamic | Options: Static, Dynamic, Kinematic. |
| Mass | 1 |  |
| Linear Drag | 0.05 |  |
| Angular Drag | 0.05 |  |
| Gravity Scale | 1 |  |
| Use Gravity | true |  |
| Freeze Rotation | false |  |
| Freeze Position X | false |  |
| Freeze Position Y | false |  |
| Freeze Position Z | false |  |
| Freeze Rotation X | false |  |
| Freeze Rotation Y | false |  |
| Freeze Rotation Z | false |  |
| Interpolate | true |  |
| Collision Detection | Discrete | Options: Discrete, Continuous. |
| Max Angular Velocity | 50 |  |
| Allow Sleep | true |  |
| Friction | 0.5 |  |
| Restitution | 0 |  |

### Box Collider

| Field | Default |
|-------|---------|
| Center | 0 0 0 |
| Size | 1 1 1 |
| Is Trigger | false |

### Sphere Collider

| Field | Default |
|-------|---------|
| Center | 0 0 0 |
| Radius | 0.5 |
| Is Trigger | false |

### Capsule Collider

| Field | Default |
|-------|---------|
| Center | 0 0 0 |
| Radius | 0.5 |
| Height | 2 |
| Direction | 1 |
| Is Trigger | false |

### Mesh Collider

| Field | Default |
|-------|---------|
| Convex | false |
| Is Trigger | false |

### Terrain Collider

Makes the Terrain on this object solid (height field collider). Without it, objects fall through the terrain.

| Field | Default | Meaning |
|-------|---------|---------|
| Material | none | Friction and bounciness of the ground. Empty = project defaults. |

### Character Controller

Capsule-based controller moved with CharacterMove(dx, dy, dz): slides along walls, climbs steps and slopes, never tunnels.

| Field | Default | Meaning |
|-------|---------|---------|
| Slope Limit | 45 | Steepest walkable slope in degrees. |
| Step Offset | 0.3 | Highest step the controller climbs automatically. |
| Skin Width | 0.02 | Small gap kept from colliders to avoid getting stuck. |
| Min Move Distance | 0 |  |
| Center | 0 0 0 |  |
| Radius | 0.5 |  |
| Height | 2 |  |
| Push Mass | 70 | How strongly the controller pushes dynamic rigidbodies. |
| Push Rigidbodies | true |  |
| Is Grounded | false |  |
| Velocity | 0 0 0 |  |
| Collision Flags | 0 | 1 = sides, 2 = above, 4 = below |

### Fixed Joint

Locks this body to another body (or the world) so they move as one.

| Field | Default | Meaning |
|-------|---------|---------|
| Connected Body | 0 | Entity this joint attaches to. None = fixed to the world. |
| Anchor | 0 0 0 | Joint position in this entity's local space. |
| Break Force | 0 | Force (N) that breaks the joint. 0 = unbreakable. |
| Break Torque | 0 | Torque (N·m) that breaks the joint. 0 = unbreakable. |
| Enable Collision | false | Allow the two connected bodies to collide with each other. |
| Broken | false |  |

### Hinge Joint

Rotates around one axis like a door or wheel, with optional limits, spring and motor.

| Field | Default | Meaning |
|-------|---------|---------|
| Connected Body | 0 | Entity this joint attaches to. None = fixed to the world. |
| Anchor | 0 0 0 | Joint position in this entity's local space. |
| Break Force | 0 | Force (N) that breaks the joint. 0 = unbreakable. |
| Break Torque | 0 | Torque (N·m) that breaks the joint. 0 = unbreakable. |
| Enable Collision | false | Allow the two connected bodies to collide with each other. |
| Broken | false |  |
| Axis | 1 0 0 |  |
| Use Limits | false |  |
| Min Angle | -90 |  |
| Max Angle | 90 |  |
| Use Spring | false |  |
| Spring | 50 |  |
| Damper | 5 |  |
| Target Angle | 0 |  |
| Use Motor | false |  |
| Target Velocity | 90 |  |
| Motor Force | 100 |  |
| Current Angle | 0 |  |

### Spring Joint

Keeps two points at a distance with a spring (ropes, bungees, suspension).

| Field | Default | Meaning |
|-------|---------|---------|
| Connected Body | 0 | Entity this joint attaches to. None = fixed to the world. |
| Anchor | 0 0 0 | Joint position in this entity's local space. |
| Break Force | 0 | Force (N) that breaks the joint. 0 = unbreakable. |
| Break Torque | 0 | Torque (N·m) that breaks the joint. 0 = unbreakable. |
| Enable Collision | false | Allow the two connected bodies to collide with each other. |
| Broken | false |  |
| Auto Configure Connected Anchor | true |  |
| Connected Anchor | 0 0 0 |  |
| Spring | 10 |  |
| Damper | 0.2 |  |
| Min Distance | 0 |  |
| Max Distance | 0 | 0 = rest at the starting distance. |

### Slider Joint

Slides along one axis (pistons, elevators, drawers) with optional limits and motor.

| Field | Default | Meaning |
|-------|---------|---------|
| Connected Body | 0 | Entity this joint attaches to. None = fixed to the world. |
| Anchor | 0 0 0 | Joint position in this entity's local space. |
| Break Force | 0 | Force (N) that breaks the joint. 0 = unbreakable. |
| Break Torque | 0 | Torque (N·m) that breaks the joint. 0 = unbreakable. |
| Enable Collision | false | Allow the two connected bodies to collide with each other. |
| Broken | false |  |
| Axis | 1 0 0 |  |
| Use Limits | true |  |
| Min Distance | -1 |  |
| Max Distance | 1 |  |
| Use Motor | false |  |
| Target Speed | 1 |  |
| Motor Force | 100 |  |
| Current Position | 0 |  |

### Ball Joint

Free rotation around a shared point (chains, pendulums).

| Field | Default | Meaning |
|-------|---------|---------|
| Connected Body | 0 | Entity this joint attaches to. None = fixed to the world. |
| Anchor | 0 0 0 | Joint position in this entity's local space. |
| Break Force | 0 | Force (N) that breaks the joint. 0 = unbreakable. |
| Break Torque | 0 | Torque (N·m) that breaks the joint. 0 = unbreakable. |
| Enable Collision | false | Allow the two connected bodies to collide with each other. |
| Broken | false |  |

### Constant Force

Applies a continuous force and torque every physics step.

| Field | Default | Meaning |
|-------|---------|---------|
| Force | 0 0 0 | World-space force (N). |
| Relative Force | 0 0 0 | Force in the body's local space. |
| Torque | 0 0 0 |  |
| Relative Torque | 0 0 0 |  |

### Radial Force

Pushes physics objects away from this point: a constant force, or an impulse when fired (Fire Impulse button, Fire On Start, or from scripts).

| Field | Default | Meaning |
|-------|---------|---------|
| Radius | 5 |  |
| Falloff | Constant | Options: Constant, Linear. |
| Impulse Strength | 10 |  |
| Impulse Vel Change | false | Change velocity directly, ignoring mass. |
| Force Strength | 0 |  |
| Fire On Start | false |  |
| Fire Impulse | none |  |

### Buoyancy

Floats a Rigidbody on Water Bodies: each pontoon pushes up as it sinks (half under water carries its share of the weight), so boats tilt and bob on the waves.

| Field | Default | Meaning |
|-------|---------|---------|
| Pontoons | none | Local points that feel the water. |
| Pontoon Radius | 0.5 |  |
| Buoyancy Coefficient | 1 |  |
| Water Drag | 3 |  |
| Water Angular Drag | 3 |  |
| In Water | false |  |
| Submerged | 0 |  |

### Rigidbody 2D

| Field | Default | Meaning |
|-------|---------|---------|
| Body Type | Dynamic | Options: Static, Dynamic, Kinematic. |
| Mass | 1 |  |
| Use Auto Mass | false |  |
| Linear Drag | 0 |  |
| Angular Drag | 0.05 |  |
| Gravity Scale | 1 |  |
| Freeze Rotation | false |  |
| Interpolate | true |  |
| Continuous | false |  |
| Allow Sleep | true |  |
| Material | none |  |

### Box Collider 2D

| Field | Default |
|-------|---------|
| Offset | 0 0 |
| Size | 1 1 |
| Is Trigger | false |
| Density | 1 |
| Friction | 0.5 |
| Bounciness | 0 |
| Material | none |

### Circle Collider 2D

| Field | Default |
|-------|---------|
| Offset | 0 0 |
| Radius | 0.5 |
| Is Trigger | false |
| Density | 1 |
| Friction | 0.5 |
| Bounciness | 0 |
| Material | none |

### Character Body 2D

Godot CharacterBody2D: a kinematic 2D character moved by scripts. Set Velocity and call CharacterBody2DMoveAndSlide: it slides along walls and floors, walks up slopes up to Floor Max Angle, sticks to the floor going down slopes and steps (Floor Snap Length) and stops the velocity going into walls and ceilings. Is On Floor / Wall / Ceiling tell where it touches. The shape comes from this object's Capsule / Circle / Box Collider 2D. Auto Move moves it every frame with Velocity and gravity, without a script.

| Field | Default | Meaning |
|-------|---------|---------|
| Velocity | 0 0 |  |
| Motion Mode | Grounded | Grounded: platformer (floor, walls, ceiling); Floating: top-down, every surface is a wall Options: Grounded, Floating. |
| Up Direction | 0 1 |  |
| Floor Max Angle | 45 | Degrees: steeper surfaces are walls |
| Floor Snap Length | 0.1 |  |
| Floor Stop On Slope | true | Standing still on a slope does not slide down |
| Max Slides | 4 |  |
| Collision Mask | 4294967295 |  |
| Auto Move | false | Move every frame with Velocity and gravity (no script needed) |
| Gravity Scale | 1 |  |
| Is On Floor | false |  |
| Is On Wall | false |  |
| Is On Ceiling | false |  |
| Real Velocity | 0 0 |  |

### All Physics functions

| Function | Description |
|---|---|
| `AddExplosionForce(force, x, y, z, radius, upwards = 0)` | Pushes all dynamic bodies away from a point with falloff. |
| `AddForceAtPosition(fx, fy, fz, px, py, pz)` | Applies a force at a world point (adds torque). |
| `ApplyAngularImpulse(x, y, z)` | Instant change of angular momentum. |
| `ApplyForce(x, y, z)` | Adds a continuous force (use in Update). |
| `ApplyImpulse(x, y, z)` | Adds an instant impulse (jumps, hits). |
| `ApplyTorque(x, y, z)` | Adds rotational force. |
| `ClothGetBounds([target]) -> {minX, minY, minZ, maxX, maxY, maxZ}` | World-space bounds of a simulated Cloth. |
| `EntityAddImpulse(entity, ix, iy, iz, px = ?, py = ?, pz = ?) -> bool` | Instant push on another rigidbody; with a world point it also spins it. |
| `EntityRaycast(entity, ox, oy, oz, dx, dy, dz, maxDistance = 1000) -> hit \| null` | Ray test against one entity (and its children) by visual bounds. |
| `FractureBreak(target, x = center, y, z, impulse = 0) -> int` | Shatters the object into Voronoi pieces (adds a Fracture component if missing); returns the number of pieces. Pieces fly away from the given point. |
| `FractureIsBroken(target = self) -> bool` | Whether the object has been broken (true also when it no longer exists). |
| `GetAngularVelocity() -> {x, y, z}` | Rigidbody angular velocity. |
| `GetContactImpulse() -> float` | Estimated impact impulse. |
| `GetContactNormal() -> {x, y, z}` | Contact normal (pointing from the other body to this one). |
| `GetContactOther() -> entity` | Other entity of the current collision/trigger callback. |
| `GetContactPoint() -> {x, y, z}` | Contact point of the current collision callback. |
| `GetContactRelativeVelocity() -> {x, y, z}` | Relative velocity at impact. |
| `GetFixedDeltaTime() -> float` | Physics fixed timestep in seconds. Interpolated bodies are drawn at most this far behind their simulated pose. |
| `GetGravity() -> {x, y, z}` | World gravity. |
| `GetLinearVelocity(entity = self) -> {x, y, z}` | Rigidbody velocity. |
| `GetMass() -> float` | Mass of this entity's rigidbody. |
| `GetPhysicsBackend() -> string` | Active 3D physics engine (Jolt or MuJoCo). |
| `IsSleeping() -> bool` | True if the rigidbody is asleep. |
| `JointGetAngle() -> float` | Current hinge angle in degrees. |
| `JointIsBroken() -> bool` | True if a joint on this entity broke. |
| `JointSetMotor(enabled, targetVelocity, maxForce)` | Drives this entity's Hinge (deg/s) or Slider (m/s) joint motor. |
| `OverlapBox(x, y, z, hx, hy, hz, layerMask = -1) -> [entity]` | Entities whose colliders overlap an axis-aligned box (half extents). |
| `OverlapSphere(x, y, z, radius, layerMask = -1) -> [entity]` | Entities whose colliders overlap a sphere. |
| `RagdollActivate(target, ix = 0, iy = 0, iz = 0, px = 0, py = 0, pz = 0) -> bool` | Switches a skinned character from animation to a physics ragdoll built from its skeleton (adds a Ragdoll component if missing). With a point the impulse is applied to the body nearest to it; without one it is spread over the whole body by mass (the character is shoved as one piece). |
| `RagdollDeactivate(target = self) -> bool` | Removes the ragdoll bodies and returns to animation. |
| `RagdollGetBodyCount(target = self) -> int` | Number of physics bodies of the active ragdoll. |
| `RagdollIsActive(target = self) -> bool` | Whether the ragdoll is simulating. |
| `Raycast(ox, oy, oz, dx, dy, dz, maxDistance = 1000, layerMask = -1, ignoreSelf = false) -> {entity, name, point, normal, distance, isTrigger}` | Casts a ray; returns the closest hit or null. ignoreSelf skips this entity (e.g. the character capsule). |
| `RaycastAll(ox, oy, oz, dx, dy, dz, maxDistance = 1000, layerMask = -1) -> [hit]` | All hits along a ray, nearest first. |
| `RayCastForceUpdate(entity = self) -> bool` | Re-cast the ray immediately (after moving it this frame); returns whether it hits. |
| `RayCastGetCollider(entity = self) -> entity` | Object hit by the Ray Cast component (null when not colliding). |
| `RayCastGetDistance(entity = self) -> float` | Distance to the hit point (-1 when not colliding). |
| `RayCastGetNormal(entity = self) -> {x, y, z}` | Surface normal at the hit point (null when not colliding). |
| `RayCastGetPoint(entity = self) -> {x, y, z}` | World hit point of the Ray Cast component (null when not colliding). |
| `RayCastIsColliding(entity = self) -> bool` | Whether the Ray Cast component's ray hits something this frame. |
| `RayCastSetTarget(entity, x, y, z = 0) -> bool` | Change the ray's local end point. |
| `SceneRaycast(ox, oy, oz, dx, dy, dz, maxDistance = 1000, ignoreEntity = -1) -> {entity, name, point, normal, distance} \| null` | Ray test against visual bounds (meshes, sprites); works in the editor without physics. |
| `SetAngularVelocity([entity,] x, y, z)` | Sets rigidbody angular velocity. |
| `SetGravity(x, y, z)` | Sets world gravity. |
| `SetLinearVelocity([entity,] x, y, z)` | Sets rigidbody velocity. |
| `ShapeCastForceUpdate(entity = self) -> bool` | Sweeps the shape again right now (after moving it in the same frame). |
| `ShapeCastGetCollider(entity = self, index = 0) -> entity` | Object of a Shape Cast result (null if out of range). |
| `ShapeCastGetCollisionCount(entity = self) -> int` | How many objects the Shape Cast touches (nearest first). |
| `ShapeCastGetNormal(entity = self, index = 0) -> {x, y, z}` | Contact normal of a Shape Cast result (null if out of range). |
| `ShapeCastGetPoint(entity = self, index = 0) -> {x, y, z}` | Contact point of a Shape Cast result (null if out of range). |
| `ShapeCastGetSafeFraction(entity = self) -> float` | How far (0..1 of the way to Target Position) the shape can move without touching anything. |
| `ShapeCastIsColliding(entity = self) -> bool` | Whether the Shape Cast component's swept shape touches something this frame. |
| `ShapeCastSetTarget(entity, x, y, z = 0) -> bool` | Sets the Shape Cast's local target position. |
| `SphereCast(ox, oy, oz, radius, dx, dy, dz, maxDistance = 1000, layerMask = -1, ignoreSelf = false) -> hit` | Sweeps a sphere; returns the first hit or null. |
| `Teleport(x, y, z)` | Moves the entity and its physics body instantly. |
| `WakeUp()` | Wakes the rigidbody. |

### All Physics 2D functions

| Function | Description |
|---|---|
| `ApplyForce2D(x, y)` | Adds a 2D force. |
| `ApplyForceAtPosition2D(fx, fy, px, py)` | Applies a force at a world point. |
| `ApplyImpulse2D(x, y)` | Adds a 2D impulse. |
| `ApplyTorque2D(torque)` | Applies torque to this Rigidbody 2D. |
| `CharacterBody2DGetFloorNormal(entity = self) -> {x, y}` | Floor normal when on the floor (null otherwise). |
| `CharacterBody2DGetRealVelocity(entity = self) -> {x, y}` | How fast the body actually moved in the last move. |
| `CharacterBody2DGetVelocity(entity = self) -> {x, y}` | Velocity after the last move (parts going into walls / floors removed). |
| `CharacterBody2DGetWallNormal(entity = self) -> {x, y}` | Wall normal when touching a wall (null otherwise). |
| `CharacterBody2DIsOnCeiling(entity = self) -> bool` | Whether the last move ended touching a ceiling. |
| `CharacterBody2DIsOnFloor(entity = self) -> bool` | Whether the last move ended standing on a floor. |
| `CharacterBody2DIsOnWall(entity = self) -> bool` | Whether the last move ended touching a wall. |
| `CharacterBody2DMoveAndSlide(entity = self, dt = frame time) -> bool` | Godot move_and_slide: moves the Character Body 2D by Velocity * dt, sliding along surfaces; true if it touches something. |
| `CharacterBody2DSetVelocity(entity, x, y) -> bool` | Sets the Character Body 2D velocity (units / second). |
| `GetAngularVelocity2D(entity = self) -> float` | Rotation speed of a Rigidbody 2D. |
| `GetGravity2D() -> {x, y}` | 2D world gravity. |
| `GetLinearVelocity2D(entity = self) -> {x, y}` | 2D rigidbody velocity. |
| `GetMass2D() -> float` | Mass of this Rigidbody 2D. |
| `OverlapBox2D(x, y, halfWidth, halfHeight, angle = 0, layerMask = -1) -> [entity]` | Entities overlapping a box. |
| `OverlapCircle2D(x, y, radius, layerMask = -1) -> [entity]` | Entities overlapping a circle. |
| `Raycast2D(ox, oy, dx, dy, maxDistance = 1000, layerMask = -1, ignoreSelf = false) -> {entity, name, point, normal, distance}` | 2D ray cast; closest hit or null. |
| `RaycastAll2D(ox, oy, dx, dy, maxDistance = 1000, layerMask = -1) -> [hit]` | All 2D hits along a ray, nearest first. |
| `SetAngularVelocity2D(velocity) / SetAngularVelocity2D(entity, velocity)` | Sets the rotation speed of a Rigidbody 2D. |
| `SetGravity2D(x, y)` | Sets 2D world gravity. |
| `SetLinearVelocity2D([entity,] x, y)` | Sets 2D rigidbody velocity. |
| `Teleport2D(x, y, angle = current)` | Moves the entity and its 2D body instantly. |


## Related

- [Components](../Reference/Components.md): every physics component field.
- [2D, Tilemaps & Grids](19-2DAndTilemaps.md)
