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

## Fields and defaults

Every field of these components with the value a new component starts with.

### Animator

| Field | Default |
|-------|---------|
| Playing | true |
| Speed | 1 |
| Clip | 0 |
| Time | 0 |

### Blend Shapes

Morph target weights of the model (Unity Blend Shapes, Unreal Morph Targets): sliders per shape; animation clips with morph curves add to these. Scripts: SetBlendShapeWeight(entity, "Name", w), GetBlendShapeWeight, GetBlendShapeCount / Name.

| Field | Default |
|-------|---------|
| Blend Shapes | 0 |
| Active | 0 |

### Bone Attachment

Socket: keeps this entity on a bone of the skinned model above it (weapons, props, hats). Updated after animation every frame.

| Field | Default |
|-------|---------|
| Bone | hand_r |
| Position Offset | 0 0 0 |
| Rotation Offset | 0 0 0 |

### IK Rig

Solves the chains of an IK Rig (.cqikrig) to their target objects while the game plays.

| Field | Default |
|-------|---------|
| Rig | none |
| Weight | 1 |

### Playable Director

Plays a Timeline (.cqtimeline): cutscenes, camera moves, activation, property and audio sequences. Edit it in Window > Timeline; scripts use TimelinePlay / TimelinePause / TimelineSetTime.

| Field | Default | Meaning |
|-------|---------|---------|
| Timeline | none |  |
| Play On Awake | true |  |
| Wrap Mode | 0 | Options: Hold, Loop, None. |
| Speed | 1 |  |

### Two Bone IK Constraint

Bends a root - mid - tip chain (arm, leg) so the tip reaches the target; the hint picks the elbow / knee direction. Put it on a child of the character.

| Field | Default |
|-------|---------|
| Weight | 1 |
| Root Bone | none |
| Mid Bone | none |
| Tip Bone | none |
| Target | 0 |
| Hint | 0 |
| Target Position Weight | 1 |
| Target Rotation Weight | 0 |

### All Animation functions

| Function | Description |
|---|---|
| `AnimationIsPlaying([entity]) -> bool` | True while the Animation component plays a clip. |
| `AnimationPlay([entity,] ["Assets/Door.cqanim"]) -> bool` | Plays the Animation component's clip (or the given Animation Clip) from the start. |
| `AnimationStop([entity]) -> bool` | Stops the Animation component (the object keeps its current pose). |
| `AnimationTime([entity]) -> float` | Seconds since the Animation component's clip started. |
| `AnimatorGetSpeed() -> float` | Playback speed of this object's Animator (1 when it has none). |
| `AnimatorPlay()` | Resumes this object's Animator (the imported model's clip player). |
| `AnimatorSetClip(index)` | Switches this object's Animator to another clip of the model (0 = the first clip). |
| `AnimatorSetSpeed(speed)` | Playback speed of this object's Animator (1 = normal). |
| `AnimatorStop()` | Pauses this object's Animator. |
| `AnimGetBool("Grounded") -> bool` | Current value of a Bool parameter of this object's Animation state machine (false if there is none). |
| `AnimGetFloat("Speed") -> float` | Current value of a Float parameter of this object's Animation state machine (0 if there is none). |
| `AnimGetNotifyCount(target = self) -> int` | How many anim notifies fired so far (debugging). Notifies call OnAnimNotify(name), notify states OnAnimNotifyBegin(name) / OnAnimNotifyEnd(name). |
| `AnimGetState(target = self, layer = 0) -> string` | Current state of an Animation (state machine) layer. |
| `AnimMontageGetName(target = self) -> string` | Name of the playing montage ("" if none). |
| `AnimMontageGetPosition(target = self) -> seconds` | Playback position of the montage clip. |
| `AnimMontageGetSection(target = self) -> string` | Current montage section. |
| `AnimMontageGetWeight(target = self) -> float` | Current blend weight of the montage (0..1). |
| `AnimMontageIsPlaying(target = self, name = null) -> bool` | Is a montage (optionally with this name) playing. |
| `AnimMontageJumpToSection(target, section) -> bool` | Jumps the playing montage to a section. |
| `AnimMontagePlay(target, "Assets/Anim/Attack.cqmontage" \| clipName, rate = 1, section = "", blendIn = -1, blendOut = -1, fromBone = "") -> seconds` | Plays a one-shot montage over the state machine (target may be the character root). fromBone limits it to that bone and its children (upper-body attacks while running). Events: OnMontageBlendingOut(name, interrupted), OnMontageEnded(name, interrupted). Returns 0 on failure. |
| `AnimMontageSetNextSection(target, fromSection, toSection) -> bool` | When fromSection ends continue with toSection (combos; "Stop" ends the montage, a section linked to itself loops). |
| `AnimMontageStop(target = self, blendOut = -1) -> bool` | Blends the playing montage out (interrupted = true). |
| `AnimPlay()` | Resumes this object's Animation state machine. |
| `AnimSetBool("Grounded", value)` | Sets a Bool parameter of this object's Animation state machine. |
| `AnimSetFloat("Speed", value)` | Sets a Float parameter of this object's Animation state machine (the Controller's parameters). |
| `AnimSetInt("Weapon", value)` | Sets an Int parameter of this object's Animation state machine. |
| `AnimSetSpeed(speed)` | Playback speed of this object's Animation state machine (1 = normal). |
| `AnimSetTrigger("Jump")` | Fires a Trigger parameter of this object's Animation state machine (consumed by the transition that uses it). |
| `AnimStop()` | Pauses this object's Animation state machine (the pose stays). |
| `GetBoneLocalPosition(target, "hand_r") -> {x, y, z}` | Position of a bone in the skinned model's own space (final pose, after IK). Independent of the model's world transform. |
| `GetBonePosition(target, "LeftHand") -> {x, y, z}` | World position of a bone of a skinned model in its final pose (after IK). Name suffixes match ("Hand" finds "mixamorig:LeftHand"). |

### All Timeline functions

| Function | Description |
|---|---|
| `TimelineBind(track, target, entity?) -> bool` | Binds a track (index or name) to an entity, like Unity's SetGenericBinding. Saved with the scene. |
| `TimelineGetDuration(entity?) -> float` | Length of the timeline in seconds. |
| `TimelineGetTime(entity?) -> float` | Current timeline time in seconds. |
| `TimelineIsPlaying(entity?) -> bool` | True while the timeline plays. |
| `TimelinePause(entity?) -> bool` | Pauses the timeline at the current time. |
| `TimelinePlay(entity?) -> bool` | Plays the Playable Director's timeline (restarts if it had finished). |
| `TimelineSetTime(seconds, entity?) -> bool` | Jumps to a time and evaluates every track (skipped signals do not fire). |
| `TimelineStop(entity?) -> bool` | Stops and rewinds the timeline. |


## Related

- [Objects & Components](04-ObjectsAndComponents.md)
- [Scripting](06-Scripting.md)
