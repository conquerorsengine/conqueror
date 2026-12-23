# Animation
<!-- icon: animation | summary: Animation Clips and the Animation window, Animator Controllers (state machines, blend trees), montages, masks, IK, Timeline, the animation script API. -->

## The pieces

| Asset (Content Browser > Create > Animation) | What it is |
|---------------------------------------------|------------|
| Animation Clip (`.cqanim`) | Keyframes for positions, rotations, scales and component fields (lights, materials, any number or colour) plus Animation Events |
| Animator Controller (`.cqcont`) | A state machine: layers, parameters, states, transitions, blend trees |
| Animator Override Controller (`.cqoverride`) | Reuses a controller with other clips (same states, transitions and parameters) |
| Blend Space / Blend Space 1D | Clips placed on a 2D grid (speed x direction) or on one axis (idle, walk, run by speed); a Blend Tree state plays them blended |
| Anim Montage (`.cqmontage`) | A one-shot animation with sections, played over the state machine (attacks, combos) |
| Avatar Mask | Which bones an Animator layer animates (for example the upper body only) |

Models imported from glTF / FBX bring their own clips and skeleton.

## Components

| Component | Use |
|-----------|-----|
| Animation (state machine) | Runs an Animator Controller (Controller slot) with Speed, Play On Awake and Apply Root Motion |
| Animation (clip player) | Plays one Animation Clip with Play Automatically, Wrap Mode (Once, Loop, Ping Pong, Clamp Forever) and Speed |
| Animator | Plays one clip of an imported model (Clip index, Speed) |
| Blend Shapes | Morph target weights of a model |
| IK Rig, Two Bone IK / Chain IK / Multi-Aim / Blend Constraint, Aim and Look At Constraint | Inverse kinematics and constraints after the animation |
| Ragdoll | Physics bodies for a skeleton |
| Spline Animate | Moves an object along a spline |
| Sprite Skin, IK 2D | 2D skeletal animation |

Every field: [Components](../Reference/Components.md).

## The Animation window

**Window > Animation > Animation** (Ctrl+6) edits the clips of the selected object (or of its parent with an Animation component):

- the property list on the left (**Add Property**, the current values) and the dopesheet or curve view on the right;
- drag the playhead on the ruler to preview (the objects return to their old values when you leave the preview);
- **record mode**: every change made in the Inspector or the Scene view becomes a key at the playhead's frame;
- Animation Events call a script function of the object at a frame;
- every edit can be undone with Ctrl+Z.

## The Animator window

**Window > Animation > Animator** (or the ribbon's **Animator**) edits an Animator Controller like Unity's Animator window:
layers, parameters, the state machine graph (pan, zoom, box select, drag, copy / paste, undo), sub-state machines, a blend tree
editor and a live view of the running state while the game plays.

Each layer can have an **Avatar Mask** (the layer's gear button > Mask).

## Timeline

**Window > Sequencing > Timeline** edits the selected Playable Director's tracks, clips, keys and signals: drag on the timeline,
preview with the playhead (the scene is restored afterwards), record keys, undo. Use it for cutscenes.

## Scripting

State machine parameters of this object's Animation component:

```
var v = CharacterGetVelocity();
AnimSetFloat("Speed", MathSqrt(v.x * v.x + v.z * v.z));
AnimSetBool("Grounded", CharacterIsGrounded());
if (IsKeyDown("Space")) { AnimSetTrigger("Jump"); }
```

| Function | What it does |
|----------|--------------|
| `AnimSetFloat / AnimSetBool / AnimSetInt(name, value)` | Sets a parameter |
| `AnimSetTrigger(name)` | Fires a trigger (the transition that uses it consumes it) |
| `AnimGetFloat / AnimGetBool(name)` | Reads a parameter |
| `AnimGetState(target = self, layer = 0)` | The current state's name |
| `AnimPlay() / AnimStop() / AnimSetSpeed(speed)` | Resume, pause, playback speed |
| `AnimMontagePlay(target, montage, rate, section ...)` | Plays a montage; `AnimMontageJumpToSection`, `AnimMontageSetNextSection` (combos), `AnimMontageStop` |
| `AnimationPlay([entity,] [clip])` / `AnimationStop` / `AnimationIsPlaying` | The clip player component |
| `AnimatorPlay() / AnimatorStop() / AnimatorSetClip(index) / AnimatorSetSpeed(speed)` | The Animator (model clip) component |
| `GetBonePosition(target, bone)` | World position of a bone in its final pose (after IK) |

An Animation Event of a clip calls its script function (with its argument) on the animated object at its time. Montage and
state notifies call `OnAnimNotify(name)` (notify states: `OnAnimNotifyBegin` / `OnAnimNotifyEnd`) in the object's scripts. The full list: [Scripting API](../Reference/ScriptingAPI.md#animation).

## Related

- [Objects & Components](04-ObjectsAndComponents.md)
- [Scripting](06-Scripting.md)
