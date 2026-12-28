# Rendering
<!-- icon: render | summary: Graphics backends, the render pipeline, lighting, shadows, post-processing, debugging. -->

## Backends

All rendering code is written against OpenGL 4.5. Vulkan, Direct3D 11, Direct3D 12 and Metal are translation layers
that implement that API on top of the native one, so every feature works the same everywhere. Details and selection
rules are in [Graphics backends](../GraphicsBackends.md).

| Backend | Default on | Select with |
|---------|-----------|-------------|
| OpenGL 4.6 (4.5 / 4.1 / 3.3, GL ES 3.2 / 3.1 / 3.0 and WebGL 2 profiles) | Linux, Android (ES), automotive (ES), web (WebGL 2) | `--opengl`, `--gl=es3.0` ... ([OpenGL profiles](29-Automotive.md#opengl-profiles)) |
| Vulkan 1.2 / 1.3 | — | `--vulkan` |
| Direct3D 11 | Windows | `--d3d11` |
| Direct3D 12 | — | `--d3d12` |
| Metal | macOS | `--metal` |

`CQ_RENDERER=<name>` and Project Settings > Player > Graphics API do the same; the command line wins.

### How the translation layers work

```
engine + ImGui (GL calls) -> glad -> GLEmu front end (GL state machine, objects, uniforms)
                                        |-> VkGL  (Vulkan)     shaders: GLSL -> SPIR-V
                                        |-> DxGL  (D3D11)      shaders: GLSL -> SPIR-V -> HLSL -> DXBC
                                        |-> D12GL (D3D12)      shaders: same DXBC, one root signature
                                        '-> MtlGL (Metal)      shaders: GLSL -> SPIR-V -> MSL
```

Shared pieces live in `Engine/src/Renderer/GraphicsAPIs/GLEmu`: the front end (`GLFrontEnd.inl`), shader reflection
(`GLReflect`: uniforms, samplers, blocks, inputs; register assignment) and texel conversion (`GLTexel`). Images are
kept in GL orientation (row 0 = bottom) and flipped once when presented, so `gl_FragCoord`, viewports, read-backs and
render-to-texture behave exactly like OpenGL.

Direct3D 11 and Metal bind at most 16 samplers in a shader stage, a 2D batch (UI, sprites, text) up to 31 textures. On
these APIs, on Direct3D 12 and on Vulkan devices with few samplers, four neighbouring texture slots of the batch share a
sampler, and `Renderer2D` puts only textures with the same filter, wrap mode, mipmap and anisotropy settings into one
group. Every image therefore keeps its import settings on every graphics API. The batch is drawn early when no group is free.

## Lighting

- Physically based shading (metallic / roughness), with Standard, Subsurface, Hair and Cloth shading models.
- Directional, point, spot and area lights; 2D lights with shadow casters for sprites.
- Shadows: cascaded shadow maps for the directional light (1–4 cascades, atlas up to 4096). Quality: Hard,
  Soft (16-tap Poisson PCF) or Very Soft (PCSS-style, variable penumbra). Bias, softness, colour and distance are in the
  Lighting panel.
- Image-based lighting from the skybox; reflection probes; baked lighting (Lighting > Generate).
- Ray traced global illumination (Lumen-style, Lighting > Post > Global Illumination (Ray Traced), `r.RTGI`): light probes
  around the camera trace rays against a two-level BVH of the scene (every mesh once, objects as instances; moving objects
  only rebuild the top level). Rays gather the sky, the sun and local lights with shadows, emissive surfaces and the
  previous frame's probes (infinite bounces). The probes replace the ambient light and the sky reflections: rooms get dark
  where the sky cannot reach, lit surfaces brighten and tint their surroundings, emissive surfaces light the scene. No
  baking; probes near the camera update every frame, distant ones less often (ray budget). Probe Spacing, View Distance,
  Rays per Probe, Update Speed, Skylight Leaking and Diffuse Color Boost are in the panel. Surfaces with baked lightmaps
  keep their baked lighting.
- Screen-space global illumination (Lumen-style screen traces, `r.SSGI`), screen-space ambient occlusion.

## Sky and atmosphere

Sky mode: **Auto** (skybox if set, procedural sky for 3D content), skybox / HDR, or **Atmosphere** (physical sky:
Rayleigh + Mie + ozone). Volumetric clouds (ray-marched, wind-driven; coverage, density, height, thickness, scale) and
volumetric fog (height falloff, anisotropy, sun scattering) are in the Lighting panel.

## Post-processing

Configured per camera / Post Process Volume; each effect has a console variable for quick toggling (see
[Console variables](../Reference/ConsoleVariables.md)).

| Effect | Notes |
|--------|-------|
| Tonemapping | Neutral (Khronos PBR Neutral, default), ACES, AgX, Reinhard; exposure in EV |
| Colour grading | contrast, saturation, temperature, tint, lift / gamma / gain |
| Auto exposure | eye adaptation with min / max EV and speed up / down |
| Bloom | threshold, knee, intensity, scatter, tint |
| Ambient occlusion | SSAO (radius, intensity, power) |
| Screen-space reflections | max distance, thickness, roughness cut-off |
| Screen-space GI | half resolution, rays per pixel, radius, temporal history |
| Anti-aliasing | FXAA (default), SMAA or TAA (projection jitter + history) |
| Depth of field | bokeh, focus distance, aperture, focal length |
| Motion blur | camera motion from depth re-projection |
| Vignette, chromatic aberration, film grain, sharpen | |
| Lens flares and halos | occlusion-tested per light |

## HDR off

**HDR** in the Lighting window (Post FX tab, script name `Post.HDR`) decides how the scene reaches the screen.

- On (default): the scene is drawn with a high range of brightness, then the effects above run.
- Off: the scene is drawn straight for the display. Exposure and the tone mapper work as before. Bloom, ambient occlusion, reflections in screen space,
  global illumination, colour grading, depth of field and the temporal methods are off. Edges are smoothed with MSAA (4x unless you choose 2x or 8x).
  Transparent objects blend with the finished colours: smoke, glass and deep water look a little different from HDR on.

Turn it off for AR and simple scenes on phones. It is the same switch as HDR in Unity's URP asset and Mobile HDR in Unreal.

## Geometry

- Meshes via Assimp (glTF, FBX, OBJ ...), automatic LOD chains (quadric simplification), Nanite-style clustered meshes
  (`VirtualGeometry` component), GPU instancing (MultiMesh), CSG shapes, terrain with sculpt / paint tools, vertex paint,
  decals, billboards, particles, splines.
- Virtual Geometry (Nanite-style): a model is split into ~128-triangle clusters and simplified into a cluster hierarchy
  (built in the background), so detail follows the on-screen error without cracks. Cluster selection runs on the GPU
  (`r.Nanite`): a compute pass tests every cluster of every object for the screen-space error, the view frustum and
  occlusion, and writes the draws; all objects that share a mesh and material are drawn by one indirect multi-draw.
  Occlusion culling is two-pass (`r.Nanite.Occlusion`): clusters visible last frame are drawn first, a depth pyramid (HZB)
  is built from the opaque depth, then the remaining clusters that became visible are drawn in the same frame (no
  popping when the camera turns). Shadow cascades use the same selection with the cascade's light volume and the coarser
  shadow error. Without GL 4.6 indirect-count draws the engine falls back to CPU selection.
- 2D: sprites, tilemaps (auto-tiling), 2D lights, pixel-perfect camera, 2D skeletons.

## Visibility and draw order

- **Frustum culling.** Every mesh, model and skinned character is tested against the camera before it is drawn.
  Static meshes use their bounding box (transformed exactly, also with non-uniform scale). Skinned characters use one
  bind-pose box per bone, moved by the current bone matrices, so animated poses (raised arms, root motion) are never cut
  off. Each shadow cascade culls casters against its own light volume, so a cascade only draws what can shadow its area.
  The Stats overlay shows how many objects were skipped (`Culled (off screen)`) and the shadow draw count.
- **Opaque sorting.** Opaque meshes and models are queued and drawn nearest first, so hidden surfaces fail the depth test
  before the expensive lighting runs. The sort distance is the distance to the object's center plus its radius, so big
  floors, walls and ceilings come after the props standing on them. Alpha-tested (cutout) materials such as leaves are
  drawn after the opaque ones, and MultiMesh batches and terrain after those. Transparent objects are drawn last,
  farthest first.
- **World text** (Text component) uses one glyph atlas per font: a whole label is a single draw call.
- In the editor a Game tab that is hidden behind another tab is not rendered while editing (the game keeps running in
  Play mode).
- `r.FrustumCulling 0` and `r.OpaqueSort 0` turn these off for debugging or comparisons.
- **Depth.** The scene's depth is a 32-bit floating point value, 1 at the camera's near plane and 0 at the far one ("reversed Z"). Two
  surfaces a millimetre apart keep their order at 100 m, also with a near plane of 3 cm. Two surfaces at exactly the same place still
  flicker: move one of them forward a little. Shaders do not have to know about it: `gl_FragCoord.z`, `gl_FragDepth` and the `u_Depth`
  texture of an image effect go from 0 (near) to 1 (far). An OpenGL ES device without `GL_EXT_clip_control` uses a 24-bit depth.

## Materials

A material is a `.cqmat` file (right-click in the Content Browser > Material). It holds everything about the surface:
base map and color, metallic and roughness (with their own maps or one packed glTF ORM map), normal map, occlusion,
emission, tiling and offset, world-aligned UVs, surface type (opaque, cutout, transparent), render face and shading
model (lit, unlit, subsurface, hair, cloth). Every object that uses the same file shares it, so editing the material
changes all of them, and edits made outside the editor are picked up while it runs.

- **Mesh Renderer.** The component has a mesh, a Materials list (Element 0) and lighting options. It has no color or
  texture fields of its own: color, textures, metallic, emission and the rest live in the material. Drag a `.cqmat`
  onto the slot, onto the object in the Scene view or onto its row in the Hierarchy, or pick one with the target
  button. **New** saves the current look as `Assets/Materials/<object>.cqmat`. New 3D objects use the read-only
  `Default Grid` material from Packages/Core. Templates and samples keep their materials in `Assets/Materials`.
- **Mesh slot.** The Mesh field works like Unity's Mesh Filter: drag a built-in mesh (Packages/Core/Meshes: Cube, Sphere,
  Plane, Cylinder) or a model file (`.glb`, `.gltf`, `.fbx`, `.obj`) onto it, or pick one with the target button. With a
  model the renderer draws the model (skinned models animate with an Animation component), shows its mesh / bone count, a
  per-object **Tint** and the model's own materials (set in the model's import settings; Extract Materials makes `.cqmat`
  files). There is no separate Model component any more; scenes and scripts that used it (`EntityAddComponent(e, "Model")`,
  the `FilePath` field) keep working and load into the Mesh Renderer.
- **Sprites.** 2D images use the Sprite Renderer (Sprite slot with the same target button: Assets, Packages > Core >
  Sprites, Scene). The old Image component was removed; older scenes load their images as Sprite Renderers. UI images on
  a Canvas use UI Image.
- **Instances.** Setting a color or texture on one object from a script, a tween or automation gives that object its
  own copy named `<material> (Instance)` (like Unity's `renderer.material`); the file and the other objects keep the
  original. The copy is saved inside the scene. The `material_bake [folder]` automation command turns these copies
  into `.cqmat` files, merging identical ones.
- **Older scenes.** Scenes saved before materials moved out of the Mesh Renderer are converted when they load: the old
  color, texture, normal / mask map, emission, tiling and clip values become the object's material.
- **Material Variant.** Right-click a material > Create Material Variant (Unity Material Variant, Unreal Material
  Instance). The variant file stores only the values you change; everything else comes from its parent and follows it.
- **Shader Graph.** Right-click > Shader Graph creates a material driven by a node graph and opens it in the Shader
  Graph editor. Double-clicking any `.cqmat` opens it there too. Inputs wired in the graph override the matching
  values in the Inspector. The graph is compiled when the material loads.
- **From a texture.** Right-click an image > Create Material makes a material with that image as its base map.

Renaming or moving a material in the Content Browser updates the scenes, prefabs and variants that refer to it.

## Render targets

A camera with a RenderTarget component renders into a texture that any material can use as `rt://Name` (security
cameras, mirrors, minimaps). A Render Texture asset (right-click > Render Texture, `.cqrt`) stores the size; drop it on
the Render Target component's Target Texture slot and on any texture slot to use it.

## Debugging

| Variable / flag | Effect |
|-----------------|--------|
| `CQ_VK_VALIDATION=1` | Vulkan validation layer |
| `CQ_D3D_DEBUG=1` | D3D11 debug device / D3D12 debug layer |
| `CQ_VKGL_DUMP`, `CQ_DXGL_DUMP`, `CQ_MTLGL_DUMP` `=<dir>` | write the translated shaders |
| `CQ_VKGL_SPLIT_SAMPLERS=1` | Vulkan: bind the 2D batch like a device with 16 samplers per stage |
| `CQ_METAL_TIMES=1` | Metal: log the GPU time and the shaders of every command buffer |
| `CQ_METAL_SPLIT=<n>` | Metal: start a new command buffer after every n encoders (1 = time per pass) |
| `CQ_METAL_STOP=<frame>` | Metal: send 40 seconds of work in this frame, to see the game come back after the system stopped it (`CQ_METAL_STOPS=2`: twice, then the system takes the graphics card away for good and the game goes on without a picture) |
| `CQ_METAL_SKIP=<name>,<name>` | Metal: leave out the draws and compute dispatches of these shaders (to find the pass that stops the GPU) |
| `CQ_METAL_EXACT_MATH=1` | Metal: compile the shaders without fast math, so that a formula gives the same number in every shader (to compare two shaders) |
| `CQ_BIAS_BY_AXES=1` or `0` | Put a texture's bias into its derivatives, or not. On by itself on Apple graphics cards, which limit the bias |
| Profiler (Ctrl+7) | CPU and GPU timings per pass, draw calls, triangles, texture memory |
| Viewport > Stats | FPS, frame time, draw calls, culled objects, shadow draws |
| `r.FrustumCulling 0` | draw everything (no camera or shadow cascade culling) |
| `r.OpaqueSort 0` | draw opaque meshes in submission order instead of nearest first |
