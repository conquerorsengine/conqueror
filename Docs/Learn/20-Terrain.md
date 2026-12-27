# Terrain
<!-- icon: terrain | summary: Creating a terrain, sculpting and painting brushes, texture layers, procedural generation and erosion, heightmaps, trees and foliage. -->

## Creating a terrain

**GameObject > 3D Object > Terrain** creates a terrain with a **Terrain Collider**. Without the collider, objects fall
through it. A new terrain is 100 x 100 m, 30 m high at its highest point, with a resolution of 129 samples per side.

Open **Window > Terrain > Terrain** and select the terrain. If the scene has no terrain yet, the panel offers **Create
Terrain**. The panel shows the size and resolution of the selected terrain and has the tools, the brush, the texture
layers, the generator and the settings.

## A first landscape

1. Create a terrain and open the Terrain panel.
2. In **Generate**, press **Generate Heightmap** to get hills, or use **Raise / Lower** to shape the ground by hand.
3. Use **Smooth** where the ground is too rough and **Flatten** where you want level ground, for example for a building.
4. In **Texture Layers**, give layer 1 a grass texture and layer 2 a rock texture, then press **Auto Paint (slope / height)**.
5. Press Play. The Terrain Collider lets a character walk on it.

Every sculpting and painting step can be undone with Ctrl+Z, or with the undo and redo buttons in the panel.

## Tools

Pick a tool in the panel, then click and drag on the terrain in the Scene view. The panel shows a short help line for the
selected tool.

| Tool | What it does |
|------|--------------|
| Raise / Lower | Raises the ground. Hold Shift to lower it. |
| Smooth | Smooths out bumps. |
| Flatten | Flattens towards the **Target Height**. Ctrl+Click takes the height under the cursor. |
| Noise | Adds natural noise detail. Shift inverts it. |
| Paint Texture | Paints the selected texture layer. |

## Brush

| Setting | Range | Meaning |
|---------|-------|---------|
| Size | 0.5 m up to half of the terrain's longer side | Radius of the brush |
| Strength | 0.01 to 1 | How much one stroke changes the ground |
| Falloff | 0 to 1 | 0 is a hard edge, 1 is a soft edge |
| Target Height | 0 to the terrain height | Only for Flatten |
| Noise Scale | 0.01 to 2 | Only for Noise |

`[` and `]` change the size. A **Brush** asset (Content Browser > Create > Terrain > Brush) makes the brush shape from a
grayscale image.

## Texture layers

A terrain blends up to **4 layers**. **Layer Count** sets how many are used. Each layer has:

| Setting | Range | Meaning |
|---------|-------|---------|
| Texture | any image | The albedo texture. **Clear** removes it. |
| Tiling | 0.1 to 1000 | How many times the texture repeats across the terrain. The default is 12. |
| Roughness | 0 to 1 | The default is 0.85. |
| Metallic | 0 to 1 | The default is 0. |

- **Fill Entire Terrain** paints one layer over the whole terrain.
- **Save as Terrain Layer** turns a layer into a shared **Terrain Layer** asset (also Create > Terrain > Terrain Layer).
  When a layer uses an asset, changes go to the asset file and every terrain that uses it updates.
- **Auto Paint (slope / height)** paints the layers by the slope and the height of the ground.

## Generate

The generator makes a heightmap from noise. Every value has a slider:

| Setting | Range | Meaning |
|---------|-------|---------|
| Seed | 0 to 999999 | The same seed gives the same terrain. The dice button picks a random one. The default is 1337. |
| Frequency | 0.2 to 16 | Size of the features. A higher value gives more, smaller hills. |
| Octaves | 1 to 10 | Layers of detail. |
| Persistence | 0.1 to 0.9 | How strong each finer layer is. |
| Lacunarity | 1.5 to 3.5 | How much finer each layer is. |
| Amplitude | 0 to 1 | Height of the hills. |
| Base Height | 0 to 1 | Height of the flat ground the hills sit on. |
| Ridged (mountains) | on / off | Sharp ridges instead of round hills. |
| Island Falloff | 0 to 1 | Lowers the edges so the terrain becomes an island. 0 is off. |
| Erosion Passes | 0 to 200 | Erosion applied while generating. |

**Generate Heightmap** replaces the current height. The three buttons below work on the whole terrain at once: **Smooth**
(2 passes), **Erode** (40 passes of thermal erosion) and **Flatten** (sets the height to 0).

## Settings

| Setting | Meaning |
|---------|---------|
| Width, Length | Size on the ground, from 1 m to 100000 m. |
| Height | Height of the highest point, from 0.1 m to 10000 m. |
| Resolution | Heightmap samples per side: 33, 65, 129, 257, 513 or 1025. Changing it resamples the terrain and clears the undo history. |
| Cast Shadows, Receive Shadows | Both are on by default. |
| Collider | Adds or removes the Terrain Collider component. |

**Import Heightmap** reads a `.png`, `.raw` or `.r16` file. **Export Heightmap** writes an 8-bit `.png` or a 16-bit `.raw`
file. Use the 16-bit file when you want to edit the terrain in another program without losing height steps.

## Trees and foliage

- **GameObject > 3D Object > Tree** makes a Tree Creator tree (trunk, branches, twigs, leaves).
- A **Foliage Volume** generates foliage inside its box from a Procedural Foliage Spawner, a Landscape Grass Type and / or a PCG
  Graph, and sits on the terrain.
- A **Wind Zone** moves the trees and the particles ([Particles & Effects](17-Particles.md)).

## Related

- [Physics](13-Physics.md): the Terrain Collider.
- [Lighting](12-Lighting.md)
