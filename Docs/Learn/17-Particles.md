# Particles & Effects
<!-- icon: particles | summary: The Particle System and its presets, Particle System assets, VFX Graph (GPU particles), force fields, wind, trails, lines and the particle script API. -->

## Particle System

**GameObject > Effects** creates a **Particle System**, or one of the presets: **Fire**, **Smoke**, **Sparks**, **Explosion**,
**Rain**, **Snow**, **Magic**, **Dust**. Turn on the Scene view's **Realtime** to see them move while editing.

The component's sections (like Unity's modules):

| Section | Fields |
|---------|--------|
| Main | Duration, Looping, Prewarm, Play On Awake, Stop Action, Start Delay, Start Lifetime / Speed / Size / Rotation, Start Color A / B (random between), Gravity Modifier, Simulation Space, Simulation Speed, Max Particles |
| Emission | Rate Over Time, Rate Over Distance |
| Shape | Shape Type, Radius, Angle, Box Size, Emit From Shell, Randomize Direction |
| Velocity Over Lifetime | Velocity, Drag |
| Noise | Noise Strength |
| Color / Size / Rotation Over Lifetime | Color Keys, Size Keys, Angular Velocity |
| Collision | Collision Plane Y, Bounce |
| Renderer | Render Mode, Blend, Texture, Sub UV (flipbook), Sort By Distance, Emissive Intensity |

A **Particle System** asset (Content Browser > Create > Rendering > Particle System) keeps the settings in a file (like an Unreal
Niagara System): put it in the component's **Asset** slot to share one effect between many objects.

## VFX Graph (GPU particles)

**Content Browser > Create > Visual Effects > VFX Graph** makes a `.cqvfx` graph (like Unity's VFX Graph) with the contexts
**Spawn > Initialize Particle > Update Particle > Output Particle**; double-click it to edit it. Each Initialize context starts a
particle system. Play it with a **Visual Effect** component: it simulates hundreds of thousands of particles on the GPU.

## Other effect components

| Component | What it does |
|-----------|--------------|
| Particle System Force Field | Pushes, pulls, swirls or slows particles inside its shape (every particle system is affected) |
| Wind Zone | Blows particles and Tree Creator trees (optionally rigidbodies); directional wind blows along -Z |
| Trail Renderer | Leaves a fading ribbon behind a moving object |
| Line Renderer | Draws a camera-facing ribbon through a list of points (lasers, ropes, paths) |

## Particle System defaults and choices

A new Particle System starts with these values, so you only change what you need:

| Setting | Default |
|---------|---------|
| Duration, Looping | 5 seconds, on |
| Start Lifetime, Start Speed, Start Size | random between 2 and 3, 2 and 4, 0.3 and 0.6 |
| Max Particles | 1000 |
| Rate Over Time, Rate Over Distance | 20 per second, 0 |
| Shape Type, Radius, Angle | Cone, 0.5, 25 degrees |
| Simulation Space | World |
| Color Over Lifetime | on (Size and Rotation Over Lifetime are off) |

Choices of the dropdown fields:

| Field | Options |
|-------|---------|
| Shape Type | Sphere, Hemisphere, Cone, Box, Circle, Edge, Point |
| Simulation Space | Local (particles move with the object), World (they stay where they were emitted) |
| Stop Action | None, Disable, Destroy (what happens to the object when a non-looping system ends) |
| Render Mode | Billboard, StretchedBillboard, HorizontalBillboard, VerticalBillboard |
| Blend | Alpha, Additive, Premultiplied |

**Color Keys** and **Size Keys** are written as `time:value` pairs separated by semicolons, with the time from 0 (birth) to 1
(end of life). The default colour keys are `0:1,1,1,1; 1:1,1,1,1` (white all life) and the default size keys are `0:1; 1:1`.
To fade out, end the colour with a zero alpha, for example `0:1,1,1,1; 1:1,1,1,0`.

**Sub UV** takes a flipbook texture for animated particles such as flames or smoke. **Emissive Intensity** (default 1) sets how
bright the particles are drawn, and Blend set to Additive suits fire, sparks and magic.

### Three quick recipes

- **A campfire:** add the **Fire** preset, then raise Rate Over Time for a bigger fire or lower Start Speed for a calmer one.
- **Sparks where a bullet hits:** keep a Particle System named Sparks in the scene with Play On Awake off, and call
  `ParticleEmitAt` at the hit point (see Scripting below).
- **Dust that follows a car:** set Rate Over Time to 0 and Rate Over Distance above 0, so the system emits while the object moves
  and stays quiet when it stands still.

## Force Field, Wind Zone and Trail Renderer fields

**Particle System Force Field** acts on every particle system inside its shape.

| Field | Default | Meaning |
|-------|---------|---------|
| Shape | Sphere | Sphere, Hemisphere, Cylinder or Box |
| Start Range, End Range | 0, 5 | No effect closer than the start range; the outer radius is the end range (half the size for a Box) |
| Directional | 0 0 0 | A constant acceleration along the field's local axes |
| Gravity Strength | 0 | Pulls towards the centre; a negative value pushes away |
| Rotation Speed | 0 | A vortex around the local Y axis, in radians per second |
| Drag | 0 | Slows the particles down |

**Wind Zone**

| Field | Default | Meaning |
|-------|---------|---------|
| Mode | Directional | Directional wind blows along -Z; Spherical wind blows inside a radius |
| Radius | 20 | Size of a Spherical zone |
| Main, Turbulence | 1, 1 | Strength of the steady wind and of the gusts |
| Pulse Magnitude, Pulse Frequency | 0.5, 0.01 | Strength and speed of the changes in the wind |
| Affect Rigidbodies, Force Scale | off, 1 | Also pushes physics bodies |

**Trail Renderer**

| Field | Default | Meaning |
|-------|---------|---------|
| Time | 1 | How long a part of the trail lasts, in seconds |
| Min Vertex Distance | 0.1 | The object must move this far before the trail adds a point |
| Start Width, End Width | 0.3, 0 | The trail narrows to nothing |
| Start Color, End Color | white, transparent white | The trail fades out |
| Blend | Alpha | Alpha or Additive |

## Scripting

```
ParticleEmitAt(FindEntity("Sparks"), hit.point.x, hit.point.y, hit.point.z, 20);
```

| Function | What it does |
|----------|--------------|
| `ParticlePlay / ParticlePause / ParticleRestart(target = this)` | Playback |
| `ParticleStop(target = this, clear = true)` | Stops emitting; `clear = false` lets live particles finish |
| `ParticleEmit([target,] count)` | Emits particles at once (also while stopped) |
| `ParticleEmitAt(target, x, y, z, count = 10)` | A burst at a world position |
| `ParticleSetRate(target, perSecond)`, `ParticleSetColor(target, r, g, b, a)` | Emission rate, start colour |
| `ParticleSetPreset(target, "Fire")` | Applies a preset |
| `ParticleGetCount`, `ParticleIsPlaying`, `ParticleGetBounds` | Live state |

The full list: [Scripting API](../Reference/ScriptingAPI.md#particles).

## Related

- [Components](../Reference/Components.md#effects): every effect component field.
- [Performance](25-Performance.md)
