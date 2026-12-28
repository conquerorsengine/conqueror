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

## Fields and defaults

Every field of these components with the value a new component starts with.

### Sprite Renderer

| Field | Default | Meaning |
|-------|---------|---------|
| Color | 1 1 1 1 |  |
| Flip X | false |  |
| Flip Y | false |  |
| Size | 1 1 |  |
| Sprite | none |  |
| Draw Mode | Simple | Options: Simple, Sliced, Tiled. |
| Pivot | 0.5 0.5 |  |
| Pixels Per Unit | 100 |  |
| Border | 0 0 0 0 |  |
| Rect | 0 0 0 0 |  |
| Tiling | 1 |  |
| Mask Interaction | None | Options: None, Visible Inside Mask, Visible Outside Mask. |
| Texture | none |  |

### Grid

Cell layout for child Tilemaps: rectangle, hexagon (pointy / flat top) or isometric.

| Field | Default | Meaning |
|-------|---------|---------|
| Cell Layout | Rectangle | Options: Rectangle, Hexagon (Pointy Top), Hexagon (Flat Top), Isometric. |
| Cell Size | 1 1 |  |
| Cell Gap | 0 0 |  |
| Plane | XY (2D) | Options: XY (2D), XZ (3D Board). |
| Show Grid In Editor | true |  |
| Editor Grid Extent | 12 |  |

### Tilemap

Paints tiles from a palette onto its Grid (Window > Tile Palette). Supports pathfinding and colliders.

| Field | Default | Meaning |
|-------|---------|---------|
| Color | 1 1 1 1 |  |
| Order In Layer | 0 |  |
| Render As 3D Tiles | false | Draws each tile as a lit prism (hex/box) using the tile's Height - great for 3D board games. |
| Cell Outlines | true |  |

### Tilemap Collider 2D

Generates static 2D colliders for every Solid tile.

| Field | Default |
|-------|---------|
| Is Trigger | false |
| Material | none |
| Friction | 0.4 |
| Bounciness | 0 |

### Navigation Agent 2D

Godot NavigationAgent2D: finds a path to Target Position over the Navigation Region 2D areas and follows it (Auto Move; with a Character Body 2D or Rigidbody 2D it moves them). Agents keep away from each other and from avoidance obstacles; an unreachable target leads to the closest point.

| Field | Default | Meaning |
|-------|---------|---------|
| Target Position | 0 0 |  |
| Has Target | false | Off: the agent stands still. |
| Max Speed | 3 |  |
| Path Desired Distance | 0.15 |  |
| Target Desired Distance | 0.15 |  |
| Radius | 0.25 |  |
| Avoidance | true |  |
| Auto Move | true | Off: only computes the path; scripts read NextPathPosition and move it. |
| Repath Interval | 0.25 |  |
| Finished | true |  |
| Reachable | true |  |
| Next Path Position | 0 0 |  |
| Velocity | 0 0 |  |
| Path Length | 0 |  |

### Navigation Region 2D

Godot NavigationRegion2D: the outline polygon is the walkable area on the XY plane. Static 2D colliders and solid / not walkable tiles inside it are cut out, everything stays Agent Radius away from walls. Overlapping or touching regions join into one area. Select it to see the walkable area.

| Field | Default | Meaning |
|-------|---------|---------|
| Outline | none | Local corners of the walkable area. |
| Cell Size | 0.1 | Smaller = more exact paths near walls, slower to bake. |
| Agent Radius | 0.25 |  |
| Parse Colliders | true | Cut out static 2D colliders and blocking tiles. |
| Travel Cost | 1 | Paths avoid regions with a higher cost. |
| Enabled | true |  |
| Walkable Cells | 0 |  |
| Baked | false |  |

### All Grid functions

| Function | Description |
|---|---|
| `GridCellToWorld(map, x, y, height = 0) -> {x, y, z}` | World position of a cell center. |
| `GridDistance(map, x0, y0, x1, y1) -> int` | Step distance between cells (hex distance on hexagon grids). |
| `GridFindPath(map, x0, y0, x1, y1) -> [{x, y}]` | A* path over walkable tiles (tile cost aware); empty if unreachable. |
| `GridNeighbors(map, x, y, diagonals = false) -> [{x, y}]` | Adjacent cells (6 on hexagon grids). |
| `GridScreenToCell(map, mouseX, mouseY) -> {x, y} \| null` | Cell under a screen point (e.g. GetMousePosition()) - click-to-move on boards. |
| `GridWorldToCell(map, x, y, z) -> {x, y}` | Cell containing a world point (projected onto the grid plane). |
| `TilemapAddTileType(map, name, r = 1, g = 1, b = 1, a = 1) -> int` | Adds a palette entry; returns its index. |
| `TilemapClear(map)` | Erases every cell. |
| `TilemapClearTile(map, x, y)` | Erases one cell. |
| `TilemapFill(map, x0, y0, x1, y1, tile)` | Fills a rectangle of cells (inclusive). |
| `TilemapFindTileType(map, name) -> int` | Palette index of a tile type by name, or -1. |
| `TilemapGetTile(map, x, y) -> int` | Palette index in a cell, or -1 when empty. |
| `TilemapGetTileHeight(map, x, y) -> float` | Top of a 3D tile (tile height + cell elevation); 0 when empty. |
| `TilemapGetTileName(map, tile) -> string` | Name of a palette entry. |
| `TilemapSetCellColor(map, x, y, r, g, b, a) -> bool` | Tints a painted cell (highlights, fog of war). |
| `TilemapSetCellElevation(map, x, y, elevation) -> bool` | Raises a painted 3D cell (hills, cliffs). |
| `TilemapSetTile(map, x, y, tile, r = 1, g = 1, b = 1, a = 1) -> bool` | Paints a palette tile into a cell (optional per-cell tint). |
| `TilemapSetTileType(map, index, props) -> bool` | Sets palette entry fields from a map: Name, Color {r,g,b,a}, Texture, Solid, Walkable, Cost, Height, Autotile (0 none, 1 = 16-tile, 2 = 47-tile blob), Terrain. |
| `TilemapTileCount(map) -> int` | Number of painted cells. |

### All Navigation 2D functions

| Function | Description |
|---|---|
| `Nav2DBake()` | Re-bakes every Navigation Region 2D (after moving obstacles or colliders by script). |
| `Nav2DClosestPoint(x, y, maxDistance = 5) -> {x, y} \| null` | Closest walkable point (NavigationServer2D map_get_closest_point). |
| `Nav2DFindPath(x0, y0, x1, y1) -> [{x, y}]` | Corner points of the shortest 2D path; ends at the closest reachable point if blocked, empty if none (NavigationServer2D map_get_path). |
| `Nav2DIsWalkable(x, y) -> bool` | True if the point is inside a baked Navigation Region 2D and not blocked. |
| `NavAgent2DDistanceToTarget([target]) -> float` | Straight-line distance from the agent to its target (Godot distance_to_target). |
| `NavAgent2DGetNextPosition([target]) -> {x, y}` | Next corner of the agent's path (Godot get_next_path_position). |
| `NavAgent2DGetPath([target]) -> [{x, y}]` | Corner points of the agent's current path (Godot get_current_navigation_path). |
| `NavAgent2DGetPathLength([target]) -> float` | Length of the agent's current path (Godot get_path_length). |
| `NavAgent2DGetVelocity([target]) -> {x, y}` | Velocity the agent wants this frame, after avoidance. |
| `NavAgent2DIsFinished([target]) -> bool` | True once the agent reached its target (Godot is_navigation_finished). |
| `NavAgent2DIsReachable([target]) -> bool` | False if the target cannot be reached and the agent walks to the closest point instead (Godot is_target_reachable). |
| `NavAgent2DSetTarget([target,] x, y) -> bool` | Sends a Navigation Agent 2D to a point (Godot target_position); it walks there itself when Auto Move is on. |


## Related

- [Physics](13-Physics.md): 2D bodies, colliders, joints and effectors.
- [Scripting API](../Reference/ScriptingAPI.md): every Tilemap and Grid function.
