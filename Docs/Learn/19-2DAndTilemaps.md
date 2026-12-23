# 2D, Tilemaps & Grids
<!-- icon: grid | summary: Sprites, the 2D view, tilemaps and the Tile Palette, hex / isometric / board grids, grid pathfinding from scripts. -->

## Sprites and the 2D view

- **GameObject > 2D Object** creates sprites (Capsule, Circle, Diamond, Hexagon, Isometric Diamond, Nine-Sliced, Pentagon,
  Square, Star, Triangle), tilemaps and the **2D Camera**. Drag any image from the Content Browser into the Scene view to make a
  sprite of it.
- The Scene view's **3D / 2D** button switches to an orthographic 2D view: the right mouse button and W A S D pan, Alt + right
  mouse zooms (see [Scene View](03-SceneView.md)).
- In 2D the Rect tool (T) moves a sprite and resizes it with its handles.

## Tilemaps

**GameObject > 2D Object > Tilemap** creates a Grid with a Tilemap: **Rectangular**, **Hexagonal - Pointy Top**,
**Hexagonal - Flat Top** or **Isometric**. **3D Object > Hex Board** and **Square Board** create the same on the ground (XZ) for
board games.

### The Tile Palette

**Window > 2D > Palette** (or the ribbon's **Tiles**) paints tiles into the selected tilemap:

| Key | Tool |
|-----|------|
| S | Select cells |
| M | Move the selection |
| B | Brush: paint |
| U | Box fill: paint a rectangle |
| G | Flood fill |
| D | Erase |
| I | Picker: take the tile under the cursor as the brush |
| [ / ] | Rotate the brush counter-clockwise / clockwise |
| Shift+[ / Shift+] | Flip the brush horizontally / vertically |
| - / = | Smaller / larger brush |
| 1 .. 9 | Choose the first nine tiles of the palette |
| Delete / Backspace | Erase the selected cells |
| Ctrl+C | Copy the selected cells into the brush |
| Ctrl+Z / Ctrl+Y | Undo / redo painting |
| Escape | Clear the selection and the copied stamp |

**Tilemap Collider 2D** turns the solid tiles into collision ([Physics](13-Physics.md)).

## Scripting the grid

| Function | What it does |
|----------|--------------|
| `TilemapSetTile(map, x, y, tile, r = 1, g = 1, b = 1, a = 1)` | Paints a palette tile into a cell (optional tint) |
| `TilemapGetTile(map, x, y)` | Palette index in a cell, or -1 when empty |
| `TilemapClearTile(map, x, y)` / `TilemapClear(map)` | Erases one cell / every cell |
| `TilemapFill(map, x0, y0, x1, y1, tile)` | Fills a rectangle of cells (inclusive) |
| `TilemapAddTileType(map, name, r, g, b, a)` | Adds a palette entry and returns its index |
| `TilemapSetTileType(map, index, props)` | Sets a palette entry's fields: Name, Color, Texture, Solid, Walkable, Cost, Height ... |
| `TilemapSetCellColor(map, x, y, r, g, b, a)` | Tints a painted cell (highlights, fog of war) |
| `TilemapSetCellElevation(map, x, y, elevation)` | Raises a painted 3D cell (hills, cliffs) |
| `GridFindPath(map, x0, y0, x1, y1)` | A* path over walkable tiles (tile costs count); empty if unreachable |
| `GridNeighbors(map, x, y, diagonals = false)` | Adjacent cells (6 on hexagon grids) |
| `GridDistance(map, x0, y0, x1, y1)` | Step distance between cells (true hex distance on hexagon grids) |
| `GridCellToWorld(map, x, y, height = 0)` | The world position of a cell's centre |
| `GridWorldToCell(map, x, y, z)` | The cell containing a world point |
| `GridScreenToCell(map, mouseX, mouseY)` | The cell under a screen point: click-to-move on boards |

```
var path = GridFindPath(map, 0, 0, 5, 3);
foreach (var cell in path) { print(cell.x, cell.y); }
```

## Related

- [Physics](13-Physics.md): 2D bodies, colliders, joints and effectors.
- [Scripting API](../Reference/ScriptingAPI.md): every Tilemap and Grid function.
