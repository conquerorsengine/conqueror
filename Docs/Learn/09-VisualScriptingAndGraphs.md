# Visual Scripting & Graphs
<!-- icon: graph | summary: Visual Scripts (like Blueprints), the Shader Graph and Material Functions, and the graph assets: State Graph, Behavior Tree, Sound Cue, MetaSound, PCG Graph, VFX Graph. -->

## Visual Scripts

**Content Browser > Create > Scripting > Visual Script Graph** makes a visual script; double-click it (or **Window > Scripting >
Visual Script**) to edit it. Like Unreal's Blueprints:

- the node canvas: drag from a pin to connect, right-click or type to search every node, the node **Palette**;
- **variables** of the script (public variables appear in the Inspector like the public fields of a text script);
- event nodes (Start, Update, Tick, collisions, triggers, clicks, create / destroy ...) start the flow; every engine function of
  the [Scripting API](../Reference/ScriptingAPI.md) is a node, plus lists, dictionaries, maths and flow control;
- copy / paste, undo, live compiling and error highlighting.

A visual script (`.cqgraph`) is a script like the text ones: drag it onto an object (or choose it under Add Component > Scripts).
Text scripts and visual scripts call each other through the same functions (`SendMessage`, `GetScriptField` ...).

## Built-in nodes

These nodes come with the engine, in the order of the node search. Besides them, every engine function of the [Scripting API](../Reference/ScriptingAPI.md) is a node of its own.

### Events

| Node | What it does |
|------|--------------|
| On Start | Called once before the first frame. |
| On Awake | Called when the script instance is created. |
| On Update | Called every frame. |
| On Late Update | Called every frame after all updates. |
| On Destroy | Called when play stops or the entity is destroyed. |
| On Enter State | State Graph: called each time this graph's state becomes active. |
| On Exit State | State Graph: called each time this graph's state is left. |
| Custom Event | Callable by name: UI buttons (OnClick), other scripts. |
| On Key Pressed | Fires on the frame a key goes down. |
| While Key Held | Fires every frame while the key is held. |
| On Mouse Click | Fires when a mouse button goes down (0 left, 1 right, 2 middle). |
| Every N Seconds | Fires repeatedly at a fixed interval. |
| On Collision | A physics contact with another collider (Unreal Event Hit). Phase: Enter, Stay or Exit; Physics: 3D or 2D. |
| On Trigger | Another collider entered, stayed in or left this trigger (Unreal Begin / End Overlap). |
| On Input Action | Input action from Project Settings > Input (Unreal Enhanced Input event): Started, Performed (Triggered) or Canceled (Completed). |

### Flow

| Node | What it does |
|------|--------------|
| Branch | If / else. |
| Sequence | Runs outputs in order. |
| For Loop | Index goes from First to Last (inclusive). |
| For Each | Loops over a list (or map keys, string characters, range). |
| While Loop | Repeats while the condition is true. |
| Do Once | Passes through only the first time (until Reset). |
| Flip Flop | Alternates between A and B. |
| Return | Stops the current event. |
| Select | Picks A if the condition is true, otherwise B. |
| Delay | Latent: continues after Duration seconds; calls while it is counting down are ignored. |
| Retriggerable Delay | Latent: every call restarts the countdown; continues Duration seconds after the last call. |
| Gate | Enter passes to Exit only while the gate is open. |
| Do N | Passes through N times (until Reset). |
| Switch on Int | Runs the output whose case equals the value, otherwise Default. |
| Switch on String | Runs the output whose case equals the text, otherwise Default. |
| Timeline | Plays a float track over time (Unreal Timeline): Update fires every frame while playing, Finished at the end. Keys: time:value pairs. |
| Throw | Throws an exception with the message (caught by Try Catch). |
| Toggle Flow | In passes to On or Off by the state; On / Off / Toggle change the state (Turned On / Turned Off fire when it changes). |
| Toggle Value | Value is On Value while on, Off Value while off; On / Off / Toggle change the state. |
| Cache | Evaluates Input once when entered and keeps the result in Output (an expensive value is not recomputed by every reader). |
| Null Check | Branches on whether the input is null. |

### Time

| Node | What it does |
|------|--------------|
| Cooldown | Enter passes to Ready when the cooldown is over and restarts it, otherwise to Not Ready; Tick fires every frame while cooling down, Completed when it ends. Reset makes it ready. |
| Timer | Counts Duration seconds: Started, Tick every frame while running, Completed at the end. Pause / Resume / Toggle (pause or resume). |
| Wait Until | Latent: continues once the condition is true (checked every frame). |
| Wait While | Latent: continues once the condition is false (checked every frame). |
| Wait For Next Frame | Latent: continues on the next frame. |

### Functions

| Node | What it does |
|------|--------------|
| Function | Entry of a function with inputs (comma separated) and an optional Return Value; call it with Call Function, or from other scripts with InvokeMethod. |
| Return Value | Ends the function and returns the value to the caller. |
| Call Function | Calls a function of this graph and gives its return value. Pure: no execution pins, called where its value is used (Unreal pure function). |

### Variables

| Node | What it does |
|------|--------------|
| Get | Value |
| Set | Value |

### Debug

| Node | What it does |
|------|--------------|
| Print | Writes to the Log panel. |

### Math

| Node | What it does |
|------|--------------|
| Negate | (-{0}) |
| Abs | MathAbs({0}) |
| Min | MathMin({0}, {1}) |
| Max | MathMax({0}, {1}) |
| Clamp | MathClamp({0}, {1}, {2}) |
| Lerp | MathLerp({0}, {1}, {2}) |
| Sin | MathSin({0}) |
| Cos | MathCos({0}) |
| Square Root | MathSqrt({0}) |
| Power | MathPow({0}, {1}) |
| Floor | MathFloor({0}) |
| Round | MathRound({0}) |
| Random Range | random(float({0}), float({1})) |
| Random Integer | Integer in [Min, Max). |
| To Integer | int({0}) |
| Formula | Evaluates an expression of the inputs a, b, c ... (and graph variables by name), e.g. "a * 2 + b"; functions: abs, sin, cos, tan, sqrt, pow, min, max, round, floor, ceil, log, exp; and, or, not. |

### Logic

| Node | What it does |
|------|--------------|
| And | ({0} && {1}) |
| Or | ({0} // {1}) |
| Not | (!{0}) |
| Is Null | ({0} == null) |
| Approximately | True when A and B differ by at most Tolerance (float comparison). |
| Comparison | Every numeric comparison of A and B at once. |
| Exclusive Or | ({0} != {1}) |
| Null Coalesce | Input when it is not null, otherwise Fallback. |

### Vector

| Node | What it does |
|------|--------------|
| Make Vector | Vector3({0}, {1}, {2}) |
| Break Vector | ({0}).z |
| Vector Add | ({0} + {1}) |
| Vector Subtract | ({0} - {1}) |
| Vector Scale | ({0} * {1}) |
| Vector Length | Vec3Length({0}) |
| Distance | Vec3Distance({0}, {1}) |
| Normalize | Vec3Normalize({0}) |

### Text

| Node | What it does |
|------|--------------|
| Append | (str({0}) + str({1})) |
| To Text | str({0}) |
| Length | len({0}) |
| Contains | ({0}).Contains({1}) |

### Literals

| Node | What it does |
|------|--------------|
| Number | Value |
| Text | Value |
| Boolean | Value |
| Key Code | Value |

### Collections

| Node | What it does |
|------|--------------|
| Add To List | {0}.Add({1}) |
| Clear List | {0}.Clear() |
| Make List | [{0}, {1}, {2}] |
| Empty List | [] |
| Get Item | ({0})[int({1})] |
| Count | len({0}) |
| List Contains | ({0}).Contains({1}) |

### Event Dispatchers

| Node | What it does |
|------|--------------|
| Call Dispatcher | Broadcasts this entity's event dispatcher: every bound custom event runs (with Value). |
| Bind Event to Dispatcher | Binds a custom event of this graph to the dispatcher of Target (empty: this entity). |
| Unbind Event from Dispatcher | Removes the binding of a custom event of this graph from the dispatcher of Target. |
| Unbind All Events from Dispatcher | Removes every binding from the dispatcher of Target. |

### Interfaces

| Node | What it does |
|------|--------------|
| Interface Message | Calls an interface function on Target; nothing happens if Target does not implement it. |
| Does Implement Interface | True when a script of Target implements the interface. |

### Structs

| Node | What it does |
|------|--------------|
| Make Struct | Builds a struct value (a dictionary with the struct's fields). |
| Break Struct | Reads every field of a struct value. |
| Set Members in Struct | Changes the connected (or edited) fields of a struct value in place. |

### Enums

| Node | What it does |
|------|--------------|
| Enum Literal | An entry of an enum asset (its index). |
| Enum To String | The name of an enum entry. |
| Switch on Enum | Runs the output of the selected enum entry. |

### Subgraphs

| Node | What it does |
|------|--------------|
| Subgraph | Runs a reusable graph asset (Unity Subgraph): its Inputs / Outputs nodes are this node's ports; each use has its own graph variables. |

### Macros

| Node | What it does |
|------|--------------|
| Inputs | Macro entry: its pins (Pins, e.g. "In:exec, Speed:number") are the macro node's inputs. |
| Outputs | Macro exit: its pins (Pins, e.g. "Out:exec, Result:number") are the macro node's outputs. |
| Macro | Runs a macro of this graph: its body is placed here inline (several exec inputs and outputs). |

### Utility

| Node | What it does |
|------|--------------|
| Comment | Comment box (Unreal): a titled, resizable, colored region behind nodes; moving it moves the nodes inside. |
| Sticky Note | Sticky note (Unity): a resizable note with a title and text. |

## Shader Graph

A **Shader Graph** material (Content Browser > Create > Shader > Shader Graph) is a material driven by a node graph. Double-click it
(or the Inspector's **Shader Graph** button on a material) to open the **Shader Graph Editor** (Window > Rendering > Shader Graph),
which previews the result. **Add Node** has:

| Menu | Nodes |
|------|-------|
| Data | Color, Float, Vec2, Vec3, Texture, TextureObj, Texture Array, Volume Texture, Cube Target, Collection Parameter, Material Function, Function Input, Function Output |
| Math | Add, Subtract, Multiply, Divide, Power, Sqrt, Abs, Sign, Ceil, Floor, Round, Fract, Mod, Min, Max, Reciprocal, Square, Log, Exp |
| Trig | Sin, Cos, Tan, Asin, Acos, Atan, ArcTan2 |
| Interpolation | Mix / Lerp, Clamp, Saturate, Step, Smoothstep, OneMinus |
| Vector | Dot, Cross, Normalize, Length, Distance, Reflect, Refract, Append, CompMask |
| Coordinates | UV, TexCoords, WorldPos, ViewDir, NormalVec, LightVec |
| Special | Time, Panner, Noise, Fresnel, NormalMap, VertexColor, Desaturate, DepthFade, SphereMask, BoxMask, CamDepthFade, ObjPosition, ObjBounds, CustomExpr |
| Logic | If |

A **Material Function** (Create > Shader > Material Function) is a Shader Graph used as one node in other graphs (Function Input /
Output nodes). A **Material Parameter Collection** (`.cqmpc`, Create > Shader) holds values many materials read (Collection Parameter
node); scripts change them with `MPCSetScalar` / `MPCSetVector`.

The other shader assets (Lit, Unlit, UI, Image Effect, Custom Render Texture, Compute, Ray Tracing Shader) are written as text; see
[Rendering](10-Rendering.md).

## Graph assets

These graphs share one editor (**Window > Scripting > Graph Editor**: canvas, node search, links, properties, undo, auto save). Create
them from the Content Browser:

| Asset | Create menu | Use |
|-------|-------------|-----|
| State Graph | Scripting | A state machine whose states each run a script (like Unity State Graph / Unreal State Tree); add it to a Script component; `StateGraphTrigger(target, "Name")` |
| Behavior Tree | AI | AI logic as composites, decorators and tasks; run it with a Behavior Tree component ([AI & Navigation](18-AINavigation.md)) |
| Sound Cue | Audio | Builds a sound each time it plays: Wave Players through Random, Mixer, Modulator and Delay nodes; put it in an Audio Source's Clip slot |
| MetaSound Source | Audio | Sound generated live: Oscillators through Envelope, Filter, Delay and Mixer; scripts change its inputs with `MetaSoundSetFloat`; play it with a MetaSound Source component |
| PCG Graph | Foliage | Procedural placement (like Unreal PCG): points from a Surface Sampler through filters into Spawn nodes; a Foliage Volume runs it (Generate) |
| VFX Graph | Visual Effects | GPU particles: Spawn > Initialize > Update > Output; play it with a Visual Effect component ([Particles & Effects](17-Particles.md)) |

## Related

- [Scripting](06-Scripting.md): text scripts in every language.
