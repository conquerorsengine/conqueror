# Lighting
<!-- icon: light | summary: The Lighting window: sky, ambient light, fog, shadows, every post effect, lightmaps and probes, setting by setting. -->

**Window > Rendering > Lighting** (or the ribbon's **Lighting**) edits the lighting of the open scene. The settings are saved with the scene.
Its tabs: Scene, Environment, Shadows, Post FX, Lightmaps, Probes and Light Explorer (every light of the scene in one table).

Lights themselves (Directional, Point, Spot, Area) are components: select a light and edit it in the Inspector (see
[Components](../Reference/Components.md)).

## Scene

Realtime and baked (mixed) lighting and the lightmapper.

### Realtime Lighting

| Setting | Range | What it does |
|---------|-------|--------------|
| Realtime Global Illumination |  | Static objects marked 'Realtime GI' receive a low resolution lightmap that is regenerated automatically when lights change. |
| Realtime Resolution |  | Texels per unit |
| Indirect Samples |  | Samples per texel for the realtime GI bake; more samples give smoother bounced light and take longer. |
| Max Bounces | 0 .. 4 | How many times light bounces in the realtime GI (0 = direct light only). |

### Mixed Lighting

| Setting | Range | What it does |
|---------|-------|--------------|
| Baked Global Illumination |  | Bake indirect lighting of Baked/Mixed lights into lightmaps. |
| Lighting Mode |  | Shadowmask: realtime direct + baked shadows. Subtractive: everything baked except the sun's dynamic shadows. Baked Indirect: only indirect light is baked. |

### Lightmapping Settings

| Setting | Range | What it does |
|---------|-------|--------------|
| Lightmapper |  | The baking method: None, Progressive CPU or Progressive GPU (preview). |
| Importance Sampling |  | Aims environment samples at the bright parts of the sky: less noise for the same sample count. |
| Direct Samples |  | Samples per texel for direct light (soft shadows of area lights get smoother with more). |
| Indirect Samples |  | Samples per texel for bounced light; the main quality / time setting of a bake. |
| Environment Samples |  | Samples per texel for sky light. |
| Max Bounces | 0 .. 8 | How many times light bounces in the bake (0 = direct only). |
| Filtering |  | Denoising of the baked lightmaps: Auto or None. |
| Lightmap Resolution |  | Texels per unit |
| Lightmap Packing |  | Auto packs the objects' lightmap UV islands into the atlas; Manual keeps your own layout. |
| Max Lightmap Size |  | The largest lightmap atlas texture: 256, 512, 1024, 2048 or 4096 (more objects spill into more atlases). |
| Use Mipmap Limits |  | Lets the texture quality setting lower the lightmaps' resolution too. |
| Lightmap Compression |  | Compression of the baked textures: None, Low Quality, Normal Quality or High Quality. |
| Ambient Occlusion |  | Bakes ambient occlusion into the lightmaps (darker corners and contacts). |
| Directional Mode |  | Directional stores the dominant light direction so normal maps still react to baked light; Non-Directional is smaller. |
| Albedo Boost | 1.0 .. 10.0 | Brightens surface colours in the bounce (more colour bleeding). |
| Indirect Intensity | 0.0 .. 5.0 | Scales all bounced light in the bake. |

### Workflow

| Setting | Range | What it does |
|---------|-------|--------------|
| Bake On Scene Load |  | Never, or If lighting data is missing: bakes the lighting when the scene opens without baked data. |
| Auto Generate |  | Regenerates lighting one second after a light or static object changes. |
| Cubemap Resolution |  | Resolution used when converting the next HDR file to a cubemap. |

## Environment

The sky, ambient light, reflections, classic fog, halos and flares.

### Sky

| Setting | Range | What it does |
|---------|-------|--------------|
| Rayleigh | 0.0 .. 4.0 | Blue sky scattering (higher = deeper blue, redder sunsets) |
| Mie | 0.0 .. 10.0 | Haze / aerosols: whiter sky and a larger sun glow |
| Mie Anisotropy | 0.0 .. 0.98 | How strongly haze scatters forward around the sun |
| Ozone | 0.0 .. 4.0 | Ozone absorption (purple twilight colors) |
| Sun Disk Size | 0.0 .. 4.0 | Size of the sun disk drawn in the procedural sky (0 hides it). |
| Intensity | 0.0 .. 8.0 | Brightness of the procedural sky atmosphere. |
| Exposure | 0.0 .. 8.0 | Brightness of the skybox texture. |
| Rotation | 0.0 .. 360.0 ° | Turns the skybox around the vertical axis (degrees). |

A moving sun (a day and night cycle) updates the sky, its ambient light and its reflections little by little, a tenth of a second per
update, so no frame gets longer. A jump of more than 10 degrees is shown at once.

### Environment Lighting

| Setting | Range | What it does |
|---------|-------|--------------|
| Source |  | Where ambient light comes from: Skybox, Color or Gradient. |
| Intensity Multiplier | 0.0 .. 8.0 | Scales the ambient (environment) light. |
| Image Based Lighting |  | Diffuse (spherical harmonics) and specular (prefiltered cubemap) lighting from the sky. |

### Environment Reflections

| Setting | Range | What it does |
|---------|-------|--------------|
| Intensity Multiplier | 0.0 .. 4.0 | Scales the sky / reflection probe reflections on glossy surfaces. |
| Sky Contribution | 0.0 .. 4.0 | Scales ambient light and reflections that come from the sky. |
| Specular Occlusion |  | Darkens reflections in occluded places (inside cracks, under objects) using the ambient occlusion. |
| Probe Resolution |  | Default resolution for newly created reflection probes. |

### Fog

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Classic fog by distance: Linear, Exponential or Exponential Squared. |
| Start |  | Linear fog: distance where the fog starts. |
| End |  | Linear fog: distance where the fog is full. |
| Density |  | Exponential fog: how quickly the fog thickens with distance. |
| Height Falloff |  | 0 = uniform fog. Larger values thin the fog with altitude. |
| Base Height |  | Height fog: the height under which the fog is full. |

### Halo, Flare & Cookie

| Setting | Range | What it does |
|---------|-------|--------------|
| Halo |  | Draws a glow halo around lights that have Halo on. |
| Halo Strength | 0.0 .. 1.0 | Brightness of the light halos. |
| Lens Flare |  | Lens flare drawn for the sun / lights with a flare. |
| Fade Speed |  | How fast a flare fades in and out when the light becomes hidden or visible. |
| Flare Strength | 0.0 .. 5.0 | Brightness of the lens flare. |
| Size | 0.01 .. 0.5 | Flare element: size on screen. |
| Offset | -1.0 .. 2.0 | Flare element: position along the line from the light through the screen centre (0 at the light, 1 at the centre). |
| Intensity | 0.0 .. 2.0 | Flare element: brightness. |

## Shadows

Realtime shadows of the sun and the other lights.

### Realtime Shadows

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Realtime shadows of the sun and the other lights. |
| Resolution |  | Size of the shadow atlas. Each cascade gets a quarter of it (two cascades: half). |
| Shadow Distance |  | How far from the camera the sun casts shadows; a shorter distance gives sharper shadows. |
| Strength | 0.0 .. 1.0 | Darkness of the shadows (1 = fully dark, 0 = no shadow). |
| Softness | 0.0 .. 4.0 | Blur of the shadow edges (soft shadows). |

### Cascades

| Setting | Range | What it does |
|---------|-------|--------------|
| Cascade Count | 1 .. 4 | The sun's shadow is split into 1 to 4 distance ranges, each with its own part of the atlas: more cascades keep near shadows sharp over a long distance. |
| Split Distribution | 0.0 .. 1.0 | 0 = uniform splits, 1 = logarithmic (more resolution near the camera). |

### Bias

| Setting | Range | What it does |
|---------|-------|--------------|
| Depth Bias |  | Moves the shadow test away from the surface to remove shadow acne (striped self-shadowing); too much detaches shadows from their objects. |
| Normal Bias |  | Moves the shadow test along the surface normal; removes acne on slopes with less detaching than Depth Bias. |

## Post FX

Everything applied to the rendered image: exposure, global illumination, reflections, fog, clouds, depth of field, motion blur, bloom, ambient occlusion, colour grading, lens effects, anti-aliasing and upscaling.

| Setting | Range | What it does |
|---------|-------|--------------|
| Post Processing |  | Turns all post-processing of the scene on or off. |

### Tonemapping & Exposure

| Setting | Range | What it does |
|---------|-------|--------------|
| Exposure (EV) | -6.0 .. 6.0 | Image brightness in exposure stops (+1 doubles the brightness). |
| Auto Exposure |  | Eye adaptation: exposure follows the average scene brightness over time (Unreal Auto Exposure). |
| Min EV | -10.0 .. 10.0 | Auto Exposure: the darkest exposure it may choose. |
| Max EV | -10.0 .. 10.0 | Auto Exposure: the brightest exposure it may choose. |
| Speed Up | 0.05 .. 20.0 | Adaptation speed when the scene gets brighter |
| Speed Down | 0.05 .. 20.0 | Adaptation speed when the scene gets darker |
| Compensation | -6.0 .. 6.0 | Auto Exposure: a fixed offset in stops on top of the measured exposure. |

### Global Illumination (Ray Traced)

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Lumen-style dynamic global illumination: light probes around the camera trace rays against the scene (sky, sun and lights with shadows, emissive surfaces, multiple bounces) and replace the ambient light. Rooms get dark where the sky cannot reach, lit surfaces brighten and tint their surroundings. No baking: updates by itself when lights or objects move. Surfaces with baked lightmaps keep their baked lighting. |
| Intensity | 0.0 .. 4.0 | Indirect lighting intensity |
| Probe Spacing | 0.5 .. 8.0 m | Distance between light probes: smaller gives finer detail and costs more |
| View Distance | 4.0 .. 96.0 m | How far from the camera the ray traced GI probes reach. |
| Rays per Probe | 32 .. 256 | Final gather quality: more rays give smoother light, probes update less often |
| Update Speed | 0.1 .. 4.0 | How fast the lighting follows changes (higher reacts faster, may flicker) |
| Skylight Leaking | 0.0 .. 1.0 | Part of the sky light that still reaches closed places |
| Diffuse Color Boost | 0.1 .. 4.0 | Strength of surface colors in bounced light |

### Global Illumination (Screen Traces)

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Lumen-style dynamic diffuse bounce light traced on screen: lit surfaces tint and brighten their neighbours.  |
| Intensity | 0.0 .. 4.0 | Strength of the screen-space bounce light. |
| Ray Length | 0.25 .. 20.0 m | How far the screen-space GI rays travel (metres). |
| Rays per Pixel | 1 .. 16 | Rays traced per pixel every frame: more is smoother and costs more. |

### Screen Space Reflections

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Glossy floors, water and metals reflect what is on screen (PBR materials). |
| Intensity | 0.0 .. 2.0 | Strength of the screen-space reflections. |
| Max Distance | 1.0 .. 200.0 m | How far the reflection rays travel (metres). |
| Thickness | 0.01 .. 4.0 m | How thick objects are assumed to be (reduces holes, may add streaks) |
| Max Roughness | 0.05 .. 1.0 | Rougher surfaces do not get screen space reflections |
| Ray Traced |  | Trace reflection rays against the scene (the BVH Path Tracing and Ray Traced GI use) instead of the screen: objects outside the view or hidden behind others reflect too. Hits visible on screen keep the lit scene colour. Like Unity HDRP Ray-Traced Reflections  |

### Volumetric Fog

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Height fog lit by the sun with shadowed light shafts (god rays) and sky light. |
| Density |  | Thickness of the volumetric fog at its base height. |
| Height Falloff |  | Fog thins out with height (0 = uniform) |
| Base Height |  | Height where the fog has its full density. |
| Scattering Distribution | -0.9 .. 0.95 | > 0: brighter when looking towards the sun |
| Sun Intensity | 0.0 .. 10.0 | Brightness of the sun light scattered in the fog (light shafts). |
| Sky Light | 0.0 .. 4.0 | Brightness of the sky light in the fog. |
| View Distance |  | How far from the camera the volumetric fog is computed. |

### Volumetric Clouds

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Raymarched 3D clouds that move, cast shadows and are lit by the sun. |
| Coverage | 0.0 .. 1.0 | How much of the sky is covered by clouds. |
| Density | 0.0 .. 4.0 | How thick and opaque the clouds are. |
| Layer Bottom |  | Height of the cloud layer's bottom. |
| Layer Thickness |  | Height of the cloud layer. |
| Shape Scale | 0.1 .. 5.0 | Larger = smaller, more frequent clouds |
| Wind Speed | 0.0 .. 100.0 m/s | How fast the clouds drift (0 = still clouds). |
| Wind Direction | 0.0 .. 360.0 ° | The direction the clouds drift (degrees). |

### Depth of Field

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Cinematic bokeh blur outside the focus distance. |
| Focus Distance |  | Distance from the camera that is in focus. |
| Aperture (f-stop) | 0.7 .. 32.0 | Smaller = stronger blur |
| Focal Length | 10.0 .. 300.0 mm | Lens focal length in millimetres: longer gives a shallower depth of field. |
| Max Blur | 1.0 .. 32.0 px | The largest blur radius in pixels. |

### Motion Blur

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Blur from camera movement (reprojected from depth). |
| Intensity | 0.0 .. 1.5 | Shutter: fraction of the frame time |
| Max Length | 1.0 .. 96.0 px | The longest motion blur streak in pixels. |

### Bloom

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Bright parts of the image glow into their surroundings. |
| Threshold |  | Brightness above which pixels start to glow. |
| Knee | 0.0 .. 1.0 | Softens the threshold: a smooth transition instead of a hard cut. |
| Intensity | 0.0 .. 4.0 | Strength of the glow. |
| Scatter | 0.0 .. 1.0 | How far the glow spreads. |

With an upscaler the glow is as wide as at the full resolution: its size does not depend on the quality mode or the screen percentage, and it is as wide with every anti-aliasing mode as with SSAA.

### Ambient Occlusion

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Screen-space ambient occlusion: darkens creases, corners and contacts (only the indirect light, like Unreal and HDRP). |
| Radius |  | The size of the area searched for occluders (metres). |
| Intensity | 0.0 .. 4.0 | Strength of the darkening. |
| Power | 0.5 .. 4.0 | Contrast of the occlusion (higher keeps light areas lighter and dark corners darker). |
| Full Resolution |  | Compute SSAO at full resolution: sharp occlusion with no grey halos past object edges, about twice the cost of half resolution. Like the Full Resolution option of Unity HDRP and Godot. |
| Ray Traced |  | Trace occlusion rays against the scene instead of reading the depth buffer: no darkening lost at the screen edges, occluders outside the view count. Like Unity HDRP Ray-Traced  |
| Rays per Pixel | 1 .. 16 | More rays give smoother occlusion and cost more |

### Color Grading

| Setting | Range | What it does |
|---------|-------|--------------|
| Enabled |  | Colour adjustments after tonemapping. |
| Temperature | -1.0 .. 1.0 | Cooler (blue, negative) or warmer (orange, positive) image. |
| Tint | -1.0 .. 1.0 | Green (negative) or magenta (positive) tint. |
| Contrast | 0.0 .. 2.0 | Contrast (1 = unchanged). |
| Saturation | 0.0 .. 2.0 | Colour saturation (0 = grey, 1 = unchanged). |

### Lens

| Setting | Range | What it does |
|---------|-------|--------------|
| Vignette |  | Darkens the image corners. |
| Vignette Intensity | 0.0 .. 1.0 | How dark the corners get. |
| Vignette Smoothness | 0.01 .. 1.0 | How soft the vignette's edge is. |
| Chromatic Aberration |  | Colour fringes toward the image edges, like a cheap lens. |
| Aberration Intensity | 0.0 .. 1.0 | Strength of the colour fringes. |
| Film Grain |  | Film-like noise over the image. |
| Grain Intensity | 0.0 .. 1.0 | Strength of the grain. |

### Anti-Aliasing

| Setting | Range | What it does |
|---------|-------|--------------|
| MSAA Samples |  | Hardware multisample count |
| EQAA Samples |  | Coverage samples / stored color samples (AMD EQAA) |
| Temporal Stability |  | Keeps thin details (gaps, distant stair edges, thin lines) from blinking while you move and smooths stair-stepped edges: the method's result is accumulated over sub-pixel jittered frames like TAA. FXAA, SMAA, MLAA, CMAA, DEAA, GBAA and SRAA then  |
| SSAA Scale | 1.25 .. 4.0 | Internal resolution multiplier per axis (2 = 4x samples). OGSSAA rounds it to a whole number. The cost grows with the square of the value. |
| History Weight | 0.5 .. 0.97 | Higher = smoother but more ghosting on fast motion |
| TAA Sharpness | 0.0 .. 1.0 | Sharpening applied after the temporal resolve |

### Upscaling

| Setting | Range | What it does |
|---------|-------|--------------|
| Quality Mode |  | Internal resolution per axis (DLSS / FSR / XeSS quality modes) |
| Render Scale | 0.33 .. 1.0 | Internal resolution per axis (1 = native) |
| Upscale Sharpness | 0.0 .. 1.0 | Sharpening done by the upscaler (FSR 1 / FSR 2 RCAS, CAS, NIS, TAAU) |
| History Weight | 0.5 .. 0.97 | TAAU history weight: higher = smoother but more ghosting on fast motion |

### Sharpening

| Setting | Range | What it does |
|---------|-------|--------------|
| Sharpen |  | Sharpens the final image |
| Sharpen Method |  | Edge-Aware: unsharp mask that leaves high-contrast edges alone. CAS: AMD Contrast Adaptive Sharpening (stronger on low-contrast detail). |
| Sharpen Amount | 0.0 .. 1.0 | Contrast-adaptive sharpening of the final image (0 = off). |

## Lightmaps

The baked lightmaps of the scene.

### Baked Lightmaps

| Setting | Range | What it does |
|---------|-------|--------------|

### Realtime Lightmaps

| Setting | Range | What it does |
|---------|-------|--------------|

## Probes

Light probes (Adaptive Probe Volume) and reflection probes.

### Adaptive Probe Volume

| Setting | Range | What it does |
|---------|-------|--------------|
| Fit Volume To Scene |  | Automatically sizes the volume around all static renderers. |
| Min Probe Spacing |  | The smallest distance between probes (near geometry). |
| Max Probe Spacing |  | The largest distance between probes (in empty space). |
| Baking Mode |  | Single Scene bakes the probes of the open scene; Baking Set bakes a set of scenes together. |
| Dilation |  | Fills probes inside geometry from their valid neighbours (removes dark leaks). |
| Virtual Offset |  | Moves probes that sit inside geometry out of it before baking. |
| Validity Threshold | 0.0 .. 1.0 | How much of a probe may see back faces before it counts as invalid. |
| Search Distance | 0.0 .. 1.0 | How far a probe may be pushed out of geometry (as a share of the spacing). |
| Geometry Bias |  | Pushes probes out of geometry along the surface normal. |
| Ray Origin Bias |  | Starts the bake rays slightly off the probe to avoid self-intersection. |

### Reflection Probes

| Setting | Range | What it does |
|---------|-------|--------------|

Anti-aliasing and upscaling (also on the Post FX tab) have their own page: [Anti-Aliasing & Upscaling](11-AntiAliasing.md).

## Related

- [Rendering](10-Rendering.md): the render pipeline and the graphics backends.
- [Performance](25-Performance.md): what each effect costs.
