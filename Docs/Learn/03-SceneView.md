# Scene View
<!-- icon: scene | summary: Navigate, select, move / rotate / scale, Snap and Collide, place objects, draw modes, view options and the grid. -->

The **Viewport** tab is the Scene view: the editor camera on the open scene. The **Game** tab next to it shows what the player sees
(the primary camera) and receives the game's input while you play.

## Moving the camera

| Input | Action |
|-------|--------|
| Right mouse drag | Orbit around the focal point (3D) / pan (2D) |
| W A S D | Move forward, left, back, right while the Scene view has focus; Q / E move down / up; hold Shift to move 2.5 times faster |
| Alt + left mouse drag | Orbit around the focal point (3D) |
| Alt + middle mouse drag | Pan |
| Alt + right mouse drag | Zoom |
| Mouse wheel | Zoom |
| F | Frame the selection (double-clicking an object does the same) |
| Orientation cube (top right) | Click a face or corner to look along that axis |

The movement speed grows with the distance from the focal point, so far away views still move quickly. In 2D, W A S D pan and the
right mouse button pans; Alt + right mouse zooms.

The keys do not move the editor camera while the game runs, so W A S D go to the game.

## Selecting

- Click an object to select it. Ctrl+click or Shift+click adds to or removes from the selection.
- Click empty space to clear the selection; Ctrl+click on empty space keeps it.
- The selected object is drawn with an orange outline (View options > Selection Outline turns it off).
- The Hierarchy selects the same objects; selecting in one shows it in the other.

## Transform tools

| Key | Tool | What it does |
|-----|------|--------------|
| Q or Ctrl+1 | Select | Selects objects without a gizmo; with Collide on you can still drag objects by their body |
| W or Ctrl+2 | Move | Arrows move along one axis, the coloured squares along two axes, the centre over the surfaces (see Collide) |
| E or Ctrl+4 | Rotate | Rings rotate around one axis, the outer ring around the view direction |
| R or Ctrl+3 | Scale | Boxes scale along one axis, the centre box uniformly |
| T | Rect | 2D: drag the object to move it, drag its handles to resize it; on 3D objects it is the move gizmo |
| Y | Transform | Move, rotate and scale handles together |

W A S D Q E move the camera while the Scene view has focus, and Q W E R leave the tool alone there. Ctrl+1 to Ctrl+4 work everywhere.

The colours are always the same: red X, green Y, blue Z. The arrows point along the positive axis.

### Local and Global

The first button of the ribbon's **Snap & Space** group switches the gizmo between **Global** (the world axes) and **Local** (the object's
own axes). Shortcut: X. Scale always uses the local axes.

### Snap

**Snap** (ribbon, Snap & Space) moves objects in steps of the **Snap step** next to it (in metres) and rotates them in 15 degree steps.
Hold **Ctrl** while dragging to turn snapping on or off for that drag only. Snap changes positions, never the object's size.

### Collide

**Collide** (ribbon, Snap & Space, on by default) keeps moved objects out of other objects, like Roblox Studio's Collisions:

- Press an object and drag it (Select or Move tool): it follows the mouse over the surfaces under the cursor and sits on top of them,
  on the floor, on another cube's top or on the side of a wall. An object you press that was not selected is selected first.
- Press the Move gizmo's centre and drag: the same surface placement.
- The Move arrows and squares stop where the selection touches another object: a cube pulled down stops on the floor and never goes
  into it. Objects that were already inside each other (placed there earlier, or with Collide off) can be moved out and along, but not
  deeper.
- With Snap on, the surface placement moves in snap steps along the surface.
- Every drag is one undo step (Ctrl+Z).
- Turn Collide off to move objects freely through each other.

> Unity has the same surface placement on the move gizmo's centre while Ctrl+Shift is held, and Unreal has a Surface Snapping toggle;
> in Conqueror's Engine it is the default and also works when you drag the object itself.

## Placing new objects

- Hierarchy **+** menu, GameObject menu or ribbon **Insert** / **Shape**: click an entry to create it at the world origin (lights a little above
  it), or drag the entry into the Scene view to place it on the surface under the cursor (the object sits on that surface).
- Drag a model, prefab, sprite, sound or material from the Content Browser into the Scene view or the Hierarchy.
- The search box at the top of the **+** menu filters every entry; Enter creates the first result.

## Draw mode

The first toolbar button chooses how the scene is drawn:

| Mode | Shows |
|------|-------|
| Shaded | The final image with lighting and post-processing |
| Wireframe | Triangle edges |
| Unlit | Albedo colours without lighting |
| Normals | Surface normals as colours |
| Lighting Only | Lighting on a white surface |
| Metallic / Roughness, Metallic, Roughness | The material channels |
| Ambient Occlusion | The screen-space ambient occlusion |
| Path Tracing | A progressive path-traced reference (Max Bounces, Samples Per Pixel, Samples Per Frame, Max Path Intensity, Temporal Accumulation) |

**3D / 2D** switches the camera between a perspective 3D view and an orthographic 2D view.

## View options

The toolbar's view menu turns parts of the Scene view on or off (they never change the game):

| Option | Effect |
|--------|--------|
| Skybox, Fog, Shadows, Post Processing | Draw these in the Scene view |
| 2D Sprites / Text | Draw sprites and text |
| Screen UI in Scene | Draw Screen Space canvases in the Scene view |
| Realtime (Always Refresh) | Play particles, water and animated materials in the Scene view (the ribbon's **Realtime** does the same) |
| Idle Hold | While nothing changes (camera, selection, edits, input) the Scene view keeps its last image instead of drawing the scene again; saves power and GPU time on laptops |
| Light & Camera Icons | Icons of lights, cameras and sounds |
| Selection Outline | The orange outline of the selection |
| Canvas Bounds | The frame of UI canvases |
| Orientation Cube | The axis cube at the top right |
| Selected Colliders & Joints / All Colliders | Physics shapes of the selection or of every object |

## Grid

The grid button toggles the floor grid; its arrow opens the grid settings: **Cell Size**, **Opacity**, **Fade Distance** (Auto when 0),
the **Minor Lines** and **Major Lines** colours, **Match Snap Value** (cell size = snap step) and **Reset**.

## Stats

**Stats** (toolbar or ribbon, Capture group) shows frames per second, frame time, draw calls, triangles, vertices, entities, meshes,
culled objects, shadow draws, lights and memory. Click its arrow to expand or collapse it.

## Related

- [Editor](02-Editor.md): every panel and the ribbon.
- [Performance](25-Performance.md): the Profiler and the Performance Report.
