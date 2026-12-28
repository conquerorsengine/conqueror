# Anti-Aliasing & Upscaling
<!-- icon: aa | summary: Every anti-aliasing method and upscaler, Temporal Stability, quality modes, sharpness and the TAA debug view. -->

Anti-aliasing removes stair-stepped edges and shimmering. Upscaling renders at a lower internal resolution and rebuilds the full
resolution image, to gain frame rate. Like Unity and Unreal they are two separate choices: the **Anti-Aliasing** method and the
**Upscaling** method.

## Where to change them

- **Lighting window > Post FX tab > Anti-Aliasing** and **Upscaling** sections (Window > Rendering > Lighting, or the ribbon's **Lighting** button).
  These settings belong to the scene.
- The console (Console panel): `r.AntiAliasing <number>`, `r.Upscaler <number>`, `r.ScreenPercentage <33..100>`,
  `r.TemporalStability 0|1`. A console change overrides the scene's value until you change it back (see
  [Console variables](../Reference/ConsoleVariables.md)).
- A method this computer cannot run (for example DLSS without an NVIDIA RTX GPU) falls back to the closest one, and the menu shows
  why it is not available.
- A Mac without a graphics card that macOS can use (a virtual machine) draws with Apple's software OpenGL. Its compiler needs many minutes
  for the TAA shader, so SMAA is drawn there instead of the temporal methods, and Temporal Stability is off.

## Anti-aliasing methods

New scenes use **FXAA** with **Temporal Stability** on, which accumulates FXAA's result over jittered frames like TAA.

| r.AntiAliasing | Name | Full name | Group | What it does |
|---|---|---|---|---|
| 0 | None | No Anti-Aliasing | Post-Process | No anti-aliasing is applied. |
| 1 | FXAA | Fast Approximate Anti-Aliasing | Post-Process | NVIDIA FXAA 3.11 quality preset 39: finds edges in the tonemapped image and blends across them by the estimated sub-pixel offset. |
| 2 | SMAA | Subpixel Morphological Anti-Aliasing | Post-Process | Jimenez SMAA 1x (Ultra): edge detection, area and search textures for the blend weights, then neighborhood blending. |
| 3 | TAA | Temporal Anti-Aliasing | Temporal | Sub-pixel jitter plus depth reprojection of previous frames (the Unreal and Unity default). |
| 4 | TAA + FXAA | Temporal Anti-Aliasing + FXAA | Temporal | TAA with an extra FXAA pass on fast-moving pixels and on newly revealed areas that have no history yet. |
| 5 | MSAA | Multisample Anti-Aliasing | Multisample | Hardware multisampling (2x / 4x / 8x) with a tonemap-weighted (Karis) resolve for HDR. |
| 6 | CSAA | Coverage Sampled Anti-Aliasing | Multisample | NVIDIA: more coverage samples than color samples (8x color / 16x coverage). |
| 7 | SSAA | Supersampling Anti-Aliasing | Supersampling | Renders the scene at 'SSAA Scale' times the resolution per axis and downsamples it with a Lanczos-2 filter. |
| 8 | FSAA | Full Scene Anti-Aliasing | Supersampling | 2x2 supersampling of the whole scene (the historical name of SSAA), downsampled with a tent filter. |
| 9 | EQAA | Enhanced Quality Anti-Aliasing | Multisample | AMD: more coverage samples than stored color samples (for example 8 coverage / 4 color). |
| 10 | MLAA | Morphological Anti-Aliasing | Post-Process | Reshetov / Jimenez GPU MLAA: area-based blending of horizontal and vertical edge patterns. |
| 11 | CMAA | Conservative Morphological Anti-Aliasing | Post-Process | Intel CMAA2: shape-based smoothing of clear edges only, without blurring the rest of the image. |
| 12 | TXAA | Temporal Multisample Anti-Aliasing | Temporal | NVIDIA TXAA style: 4x MSAA with a wide tent resolve plus TAA accumulation (softer, more stable edges). |
| 13 | TSAA | Temporal Super Sampling Anti-Aliasing | Temporal | Two jitter positions; equal-weight reprojected average of two frames (2x temporal supersampling). |
| 15 | SMAA T2x | SMAA Temporal 2x | Temporal | SMAA 1x plus a temporal resolve with two sub-sample positions. |
| 16 | TSRAA | Temporal Super Resolution Anti-Aliasing | Temporal | TSR at native resolution (anti-aliasing only). |
| 19 | DLAA | Deep Learning Anti-Aliasing (NVIDIA) | Vendor Native AA | DLSS at native resolution (anti-aliasing only). |
| 26 | FSR AA | FidelityFX Super Resolution Native AA (AMD) | Vendor Native AA | AMD FSR 2.2 at native resolution (anti-aliasing only, temporal). |
| 27 | XeSS AA | XeSS Native AA / XeAA (Intel) | Vendor Native AA | XeSS at native resolution (anti-aliasing only). |
| 28 | OGSSAA | Ordered Grid Supersampling Anti-Aliasing | Supersampling | Integer ordered-grid supersampling (2x2 / 3x3 / 4x4), downsampled with a box filter. |
| 29 | SGSSAA | Sparse Grid Supersampling Anti-Aliasing | Supersampling | Shades every sample at the sparse-grid positions of 8x MSAA (true supersampling). |
| 30 | RGSS | Rotated Grid Super Sampling | Supersampling | Shades every sample at 4x rotated-grid positions. |
| 31 | TSSAA | Temporal Super Sampling Anti-Aliasing | Temporal | id Tech 8TX style: 8 jitter positions, standard variance clipping and edge-preserving accumulation. |
| 32 | DEAA | Directionally Enhanced Anti-Aliasing | Post-Process | Finds the edge direction (Sobel) and smooths only along the edge with short and long taps. |
| 33 | GBAA | Geometry Buffer Anti-Aliasing | Post-Process | Humus GBAA: the geometry pass writes the distance to the triangle edge; pixels blend with their neighbor by that coverage. Works on every graphics API. |
| 34 | SRAA | Subpixel Reconstruction Anti-Aliasing | Multisample | Multisampled depth and normals with single-sample shading; sub-samples are reconstructed by geometric similarity. |

### Anti-aliasing settings

| Setting | Shown for | What it does |
|---------|-----------|--------------|
| MSAA Samples | MSAA | Hardware multisample count: 2, 4 or 8 |
| EQAA Samples | EQAA | Coverage samples / stored colour samples (AMD EQAA) |
| Temporal Stability | The single-frame methods and SMAA T2x | Keeps thin details (gaps, distant stair edges, thin lines) from blinking while you move and smooths stair-stepped edges: the method's result is accumulated over sub-pixel jittered frames like TAA; the single-frame methods then smooth only newly revealed pixels themselves. SMAA T2x averages only the pixels that flicker between frames |
| SSAA Scale | SSAA, OGSSAA | Internal resolution per axis (2 = 4x samples; OGSSAA rounds it to a whole number). The cost grows with the square of the value |
| History Weight | TAA, TAA + FXAA, TXAA, TSAA and the other TAA-based methods | Higher = smoother but more ghosting on fast motion |
| TAA Sharpness | The same methods as History Weight | Sharpening applied after the temporal resolve |

## Upscalers

| r.Upscaler | Name | Full name | What it does |
|---|---|---|---|
| 0 | None | Native Resolution | Renders at the output resolution (no upscaling). |
| 1 | FSR 1 | AMD FidelityFX Super Resolution 1.0 | Spatial upscaler: EASU edge-adaptive upscaling plus RCAS sharpening (open source, any GPU). With a temporal anti-aliasing method (TAA, DLAA, XeSS AA, or FXAA / SMAA with Temporal Stability) that method upscales and FSR 1 only sharpens (RCAS); with FSR AA, FSR 2 upscales and sharpens with its own RCAS. |
| 2 | CAS | AMD FidelityFX Contrast Adaptive Sharpening | Spatial upscaler: contrast adaptive sharpening with scaling (open source, any GPU). With a temporal anti-aliasing method (TAA, DLAA, XeSS AA, or FXAA / SMAA with Temporal Stability) that method upscales and CAS only sharpens; with FSR AA, FSR 2 upscales and sharpens with its own RCAS. |
| 3 | NIS | NVIDIA Image Scaling | Spatial upscaler: 6-tap directional scaling plus adaptive sharpening (open source, any GPU; at most 2x per axis). With a temporal anti-aliasing method (TAA, DLAA, XeSS AA, or FXAA / SMAA with Temporal Stability) that method upscales and NIS only sharpens (NVSharpen), like the NIS plugin for Unreal next to temporal upscaling; with FSR AA, FSR 2 upscales and sharpens with its own RCAS. |
| 4 | TAAU | Temporal Anti-Aliasing Upsampling | TAA reconstructs the output resolution from jittered low-resolution frames. |
| 5 | TSR | Temporal Super Resolution (Epic Games) | Temporal upscaler: reconstructs the output resolution from history (the Unreal Engine 5 default). |
| 6 | DLSS | Deep Learning Super Sampling (NVIDIA) | AI upscaling on NVIDIA RTX tensor cores. |
| 7 | XeSS | Xe Super Sampling (Intel) | AI upscaling on Intel XMX / DP4a. |
| 8 | MetalFX | MetalFX (Apple) | Apple Metal spatial / temporal upscaling. |
| 9 | PSSR | PlayStation Spectral Super Resolution (Sony) | PS5 Pro AI upscaling. |
| 10 | FSR 2 | AMD FidelityFX Super Resolution 2.2 | Temporal upscaler: reconstructs the output resolution from jittered frames, depth and motion vectors (open source, any GPU). |
| 11 | Bilinear | Bilinear Scaling | Plain bilinear upscaling (Unity URP Upscaling Filter: Bilinear). |
| 12 | Nearest | Nearest-Neighbor Scaling | Blocky pixel upscaling for pixel art (Unity URP Upscaling Filter: Nearest-Neighbor). |
| 13 | Lanczos | Lanczos-2 Scaling | Sharp 4x4 Lanczos upscaling with ringing suppression (Unreal secondary spatial upscaler, Godot). |
| 14 | SGSR | Snapdragon Game Super Resolution 1 (Qualcomm) | Spatial upscaler: edge-directed 12-tap Lanczos on edges only, single pass (open source, any GPU). |
| 15 | SGSR 2 | Snapdragon Game Super Resolution 2 (Qualcomm) | Temporal upscaler made for mobile GPUs: jittered frames, depth and motion vectors; 5-tap Lanczos plus a variance-clipped history in two fragment-shader passes (open source, any GPU, no compute shaders: also WebGL 2 / WebGPU). |

### Upscaling settings

| Setting | What it does |
|---------|--------------|
| Upscaler | The method (None (Native) renders at the output resolution) |
| Quality Mode | The internal resolution per axis: Ultra Quality 77 %, Quality 67 %, Balanced 59 %, Performance 50 %, Ultra Performance 33 %, Custom |
| Render Scale | Custom quality mode only: the internal resolution per axis (0.33 .. 1) |
| Upscale Sharpness | Sharpening done by the upscaler (FSR 1 / FSR 2 RCAS, CAS, NIS, TAAU) |
| History Weight | TAAU: higher = smoother but more ghosting on fast motion |

> With an upscaler the anti-aliasing method still matters: a temporal method (TAA, DLAA, XeSS AA, or FXAA / SMAA with Temporal
> Stability) gives the upscaler a clean, stable image to enlarge.
>
> While the camera moves, TAA with FSR 1, CAS or NIS builds the picture from the samples of the last eight frames, so lines, textures
> and edges stay sharp. This takes 60 MB of graphics memory for a 1920x1080 picture at Quality, and 30 MB more while objects move
> by themselves; `r.TAAURawFrames 0` turns it off to compare.
>
> While the camera stands, every pixel collects the samples of the whole jitter cycle and weights them like SSAA. The picture settles
> within half a second. Objects that move by themselves are built from the last eight frames here too.
>
> While the camera stands, these pairs keep the shadows of moving objects out of the accumulated picture and draw them anew in every
> frame at the full resolution, so a thin shadow far away neither blinks nor leaves a trail. `r.TAAUSunShadow 0` turns it off to compare.

## Choosing

| Goal | Choose |
|------|--------|
| The cleanest still and moving image | TAA (or SSAA when the GPU has the time) |
| The cheapest smooth edges | FXAA with Temporal Stability (the default) |
| Sharp pixel art | None, and Nearest Neighbor upscaling |
| More frames per second on a weak GPU | TAA with an upscaler at Quality (67 %) |
| NVIDIA RTX / Intel Arc / Apple GPUs | DLAA / DLSS, XeSS AA / XeSS, MetalFX |

## Seeing what TAA does

`r.TAADebug 1` colours every pixel by the path its history took: red moving, green settled, cyan calm, blue trusted, yellow
clamped, magenta sky, white no history. `r.TAADebug 0` turns it off.

## Related

- [Rendering](10-Rendering.md): the render pipeline, lighting, shadows and post-processing.
- [Performance](25-Performance.md): measuring the cost of each method (the Performance Report lists the TAA program per frame).
