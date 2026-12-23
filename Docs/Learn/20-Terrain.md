# Terrain
<!-- icon: terrain | summary: Creating a terrain, sculpting and painting brushes, texture layers, procedural generation and erosion, heightmaps, trees and foliage. -->

## Creating a terrain

**GameObject > 3D Object > Terrain** creates a terrain with a **Terrain Collider** (without the collider objects fall through
it). Open **Window > Terrain > Terrain** and select the terrain to edit it in the Scene view.

## Brushes

Pick a tool, then click and drag on the terrain in the Scene view:

| Tool | What it does |
|------|--------------|
| Raise / Lower | Raises the ground; hold Shift to lower it |
| Smooth | Smooths out bumps |
| Flatten | Flattens towards the Target Height; Ctrl+Click takes the height under the cursor |
| Noise | Adds natural noise detail (Noise Scale); Shift inverts it |
| Paint Texture | Paints the selected texture layer |

**Brush**: Brush Shape, Size, Strength and Falloff. `[` and `]` change the size. A **Brush** asset (Content Browser > Create >
Terrain > Brush) makes a brush shape from a grayscale image.

## Texture layers

**Texture Layers** sets how many layers the terrain blends (Layer Count); each layer has an Albedo texture, Tiling, Roughness and
Metallic, or uses a shared **Terrain Layer** asset (Create > Terrain > Terrain Layer). **Auto Paint (slope / height)** paints the
layers by the slope and height of the ground.

## Generate

Procedural terrain: **Seed**, **Frequency**, **Octaves**, **Persistence**, **Lacunarity**, **Amplitude**, **Base Height**,
**Ridged (mountains)**, **Island Falloff** and **Erosion Passes**, then **Generate Heightmap**. **Smooth**, **Erode** and
**Flatten** work on the whole terrain at once. Every change can be undone with Ctrl+Z.

## Settings

Width, Length, Height, Resolution, Cast Shadows, Receive Shadows, Collider; **Import Heightmap** and **Export Heightmap** (grayscale
images).

## Trees and foliage

- **GameObject > 3D Object > Tree** makes a Tree Creator tree (trunk, branches, twigs, leaves).
- A **Foliage Volume** generates foliage inside its box from a Procedural Foliage Spawner, a Landscape Grass Type and / or a PCG
  Graph, and sits on the terrain.
- A **Wind Zone** moves the trees and the particles ([Particles & Effects](17-Particles.md)).

## Related

- [Physics](13-Physics.md): the Terrain Collider.
- [Lighting](12-Lighting.md)
