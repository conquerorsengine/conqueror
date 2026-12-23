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
