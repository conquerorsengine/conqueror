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
