# Performance
<!-- icon: performance | summary: Stats, the Profiler, the Performance Report and Performance Experiments, Idle Hold, and what costs the most. -->

## Stats overlay

**Stats** (Scene and Game view toolbars, or the ribbon's **Capture** group) shows the frames per second and the frame time, and when
expanded the draw calls, triangles, vertices, entities, meshes, objects culled off screen, shadow draws, lights, 2D quads, sprites,
text and the memory used by textures and meshes.

## Profiler

**Window > Analysis > Profiler** (Ctrl+7, or the ribbon's **Profiler**) records the CPU and GPU time of every frame:

- CPU samples are grouped by category (Rendering, Physics, Scripts, Editor, Audio ...); GPU rows are the render passes measured
  with GPU timestamps (Opaque, Shadows, SSAO, SSGI, TAA, Bloom, Final ...).
- Captures are saved under the project's `Library/Profiler` folder.

## Performance Report

**Debug > Performance Report** records 240 rendered frames (about 4 seconds at 60 FPS, 25 seconds at 10 FPS) and writes
`PerformanceReport.txt` into the project folder:

- the GPU name and graphics API, the size of the window, the Viewport and the Game view, and the number of frames; on Windows also
  whether the computer is plugged in or runs on its battery, where Windows holds the processor and the graphics card down;
- the median CPU and GPU frame time and the frame rate they allow: the usual frame, which a few stopped frames do not change;
- the average CPU and GPU frame time;
- the slowest frame and the 99th percentile;
- on Direct3D 11, the draw calls, binding calls, target changes and buffer writes per frame, and the time spent inside the graphics
  driver's calls (measured in 40 extra frames, because timing every call slows the frame down). The number in brackets is waiting: the driver holds the CPU until the GPU has caught up. On a slow GPU this wait is
  also inside the CPU sample of whatever pass made the call, so a pass can look expensive on the CPU without doing any work;
- **GPU passes**: the average milliseconds per frame of every render pass, largest first, with the median and the number of frames the pass
  ran in;
- **CPU samples**: the same for the CPU. A row contains the rows that ran inside it; `(own ...)` is the time without them. Every open
  panel of the editor has its own row (`GUI.Hierarchy`, `GUI.Inspector`, `GUI.ContentBrowser` ...);
- **Slowest frames**: the eight longest frames, their place in the recording and the rows that took the time in them.

Keep the editor window open while it records: a minimized window renders nothing and its frames are not counted (it gives up
after 45 seconds with what it has).

The TAA pass also shows which of its three programs ran: `TAA program: still (TAAStill)` while the camera stands still,
`TAA program: moving (TAAMove)` while it moves and `TAA program: full (TAA)` in frames with particles, water, a light change,
a widening field of view or the TAA debug view. The still program runs only in the 16x16 pixel regions a moving object reaches
(the object, its shadow, its occlusion); the rest of the image runs its shorter form, `TAA program: still, plain regions
(TAAStillPlain)`, with the same result. `TAA regions` is the small pass that finds the regions. Together they are the `TAA` row;
`r.TAARegions 0` turns the split off to compare.

The `SSGI` row (bounce light) contains `SSGI rays`, `SSGI accumulation` and `SSGI filter`. The filter exists in two versions with the same image; the
engine times both in the first seconds and keeps the one that is faster on this graphics card. The report's `SSGI filter:` line shows the choice and both
times, `r.SSGIFilterGroups` sets one by hand.

The `Opaque` row is the scene's surfaces. Opaque materials with the standard shading model run a program less than half as long
while no point, spot or area light, reflection or light probe, traced GI or lightmap reaches anything on screen; as soon as one does,
the whole program takes over, with the same result. A light with an intensity of 0, or whose range ends outside the view, costs
nothing. So a scene lit by the sun and the sky draws fastest, and a small **Range** on local lights helps.
`r.PlainSurfaces 0` turns the short programs off to compare.

> Sending a report with a bug about speed helps most: it names the GPU and shows exactly which pass costs the time.

## Performance Experiments

**Debug > Performance Experiments** runs the open scene several times with one setting changed at a time and writes the GPU time
of every step to `PerformanceExperiments.txt` in the project folder. Every step renders 30 warm-up frames and then 90 measured
frames, of which the median is written. The steps:

| Step | Console command |
|------|-----------------|
| baseline (the project's settings) | |
| SSAO off | `r.SSAO 0` |
| SSAO at half resolution | `r.SSAOFullRes 0` |
| SSGI off | `r.SSGI 0` |
| SSGI filter in compute groups | `r.SSGIFilterGroups 1` |
| SSGI filter as a pixel shader | `r.SSGIFilterGroups 0` |
| TAA not by regions | `r.TAARegions 0` |
| Short surface programs off | `r.PlainSurfaces 0` |
| Bloom off | `r.Bloom 0` |
| Shadows off | `r.Shadows 0` |
| Volumetric clouds off | `r.VolumetricClouds 0` |
| Screen space reflections off | `r.SSR 0` |
| Volumetric fog off | `r.VolumetricFog 0` |
| Depth of field off | `r.DepthOfField 0` |
| Motion blur off | `r.MotionBlur 0` |
| Sky atmosphere off | `r.SkyAtmosphere 0` |
| Anti-aliasing off / FXAA / TAA | `r.AntiAliasing 0`, `1`, `3` |
| all post-processing off | `r.PostProcess 0` |

The experiments only measure: every change is a console override, and the overrides are cleared when they finish. They show which effect costs the most on your GPU so
you can decide what to keep.

## Idle Hold

While nothing changes in the Scene view (camera, selection, edits, input), **Idle Hold** (Scene view options) keeps the last image
instead of drawing the scene again, which saves power and GPU time on laptops. Turn it off when you want the Scene view to keep
drawing (for example to watch an animated material).

## Debug views while playing

**Debug > Visible Collision Shapes**, **Visible Navigation** and **Visible Paths** draw colliders, the navigation mesh and agent
paths in the Game view while playing.

## What usually costs the most

| Cost | Lever |
|------|-------|
| Resolution | An upscaler with a temporal anti-aliasing method ([Anti-Aliasing & Upscaling](11-AntiAliasing.md)) |
| Screen-space GI, AO and reflections | The Lighting window's Post FX tab |
| Shadows | Shadow Distance and Cascade Count (Lighting window > Shadows tab). Objects that share a mesh are drawn into each cascade in one call, so many copies of one mesh cost far fewer calls than many different meshes |

## Related

- [Scene View](03-SceneView.md): Stats and Idle Hold in the Scene view.
- [Console variables](../Reference/ConsoleVariables.md): every `r.*` variable.
