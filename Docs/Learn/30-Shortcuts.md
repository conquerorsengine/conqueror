# Keyboard Shortcuts
<!-- icon: keyboard | summary: Every editor shortcut in one place: tools, scenes, the Scene view camera, the Content Browser, the code editor, the Tile Palette. -->

Shortcuts do not fire while you type in a text field.

## Editor

| Shortcut | Action |
|----------|--------|
| Ctrl+P | Play / Stop |
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Ctrl+C / Ctrl+X / Ctrl+V | Copy / Cut / Paste the selected GameObjects |
| Ctrl+D | Duplicate |
| Ctrl+A | Select all |
| F2 | Rename |
| Delete | Delete the selection |
| Ctrl+N | New scene |
| Ctrl+O | Open a scene |
| Ctrl+S / Ctrl+Shift+S | Save / Save As |
| Ctrl+Shift+B | Build Settings |
| Ctrl+6 | Animation window |
| Ctrl+7 | Profiler |

## Tools (edit mode)

| Shortcut | Tool |
|----------|------|
| Q or Ctrl+1 | No tool (select only) |
| W or Ctrl+2 | Move |
| E or Ctrl+4 | Rotate |
| R or Ctrl+3 | Scale |
| T | Rect (2D) |
| Y | Universal (move + rotate + scale) |
| X | Switch the gizmo between Global and Local |

While the Scene view has focus, W A S D Q E move the camera, so Q W E R do not change the tool there. Click another panel first, or
use Ctrl+1 to Ctrl+4, which work in the Scene view too. In the Visual Script window Ctrl+1 to Ctrl+9 set bookmarks instead.

## Scene view camera

| Input | Action |
|-------|--------|
| Right mouse drag | Orbit around the focal point (3D) / pan (2D) |
| W A S D + Q / E | Move forward, left, back, right, down / up while the Scene view has focus (Shift: 2.5x faster) |
| Alt + left mouse | Orbit (3D) |
| Alt + middle mouse | Pan |
| Alt + right mouse / mouse wheel | Zoom |
| F | Frame the selection |
| Ctrl while dragging the gizmo | Turn Snap on or off for this drag |

## Play mode

| Shortcut | Action |
|----------|--------|
| Escape or Shift+F1 | Free the mouse cursor when the game has locked it |

## Content Browser

| Shortcut | Action |
|----------|--------|
| Ctrl+C / Ctrl+X / Ctrl+V | Copy / Cut / Paste files |
| Ctrl+D | Duplicate the file |
| F2 | Rename |
| Delete | Delete (asks first) |
| Enter | Open the file, or enter the folder |
| Backspace | Back to the previous folder |
| Ctrl+Alt+C | Copy the file's path (relative to the project) |
| Alt+P | Properties of the file |
| Ctrl+R | Refresh (rebuilds the thumbnails) |

## Code editor

| Shortcut | Action |
|----------|--------|
| Ctrl+S / Ctrl+Shift+S | Save / Save all |
| Ctrl+F / Ctrl+H | Find / Find and replace |
| F3 / Shift+F3 | Next / previous match |
| Ctrl+G | Go to line |
| Ctrl+W | Close the file |
| Ctrl+= / Ctrl+- / Ctrl+0 | Larger / smaller / default text size |

## Animation window

| Shortcut | Action |
|----------|--------|
| Space | Play or stop the animation (in edit mode) |
| K | Add a key at the current time |
| Delete / Backspace | Delete the selected keys |
| Ctrl+C / Ctrl+V | Copy keys / paste them at the current time |
| F | Fit the animation into the view |
| , / . | Previous / next frame (Alt: previous / next key, Shift: first / last key) |

## Animator window

| Shortcut | Action |
|----------|--------|
| Delete / Backspace | Delete the selection |
| Ctrl+Z / Ctrl+Y | Undo / Redo (Ctrl+Shift+Z also redoes) |
| Ctrl+C / Ctrl+V / Ctrl+D | Copy / Paste / Duplicate |
| Ctrl+S | Save |
| Ctrl+A | Select all states |
| F | Frame the whole graph |
| F2 | Rename the selected state |

## Visual Scripting window

| Shortcut | Action |
|----------|--------|
| Delete / Backspace | Delete the selected nodes |
| Ctrl+C / Ctrl+V / Ctrl+D | Copy / Paste / Duplicate |
| Ctrl+Z / Ctrl+Y | Undo / Redo (Ctrl+Shift+Z also redoes) |
| Ctrl+S | Save |
| F | Frame the whole graph |
| C | Put the selected nodes in a comment box |
| Q | Straighten the links of the selected nodes |
| Ctrl+F / Ctrl+Shift+F | Find / Find in all graphs |
| Ctrl+1 to Ctrl+9 | Save a bookmark |
| Shift+1 to Shift+9 | Jump to a bookmark |
| F9 | Toggle a breakpoint on the selected (or hovered) nodes |
| F8 | Continue after a breakpoint stopped the game |
| Space or Tab (mouse over the graph) | Open the add-node menu |

## Graph assets (Behavior Trees and other node assets)

The same editing keys as the Visual Scripting window: Delete / Backspace, Ctrl+C / Ctrl+V / Ctrl+D, Ctrl+Z / Ctrl+Y (Ctrl+Shift+Z
redoes too), Ctrl+S to save and F to frame the graph. Space or Tab with the mouse over the graph opens the add-node menu.

## Shader Graph

| Shortcut | Action |
|----------|--------|
| Space (mouse over the graph) | Open the node search at the mouse position |
| Delete | Delete the selected nodes |

## Sprite Editor

| Shortcut | Action |
|----------|--------|
| Ctrl+Z / Ctrl+Y | Undo / Redo (Ctrl+Shift+Z also redoes) |
| Ctrl+S | Apply |
| F | Frame the whole sheet |
| Delete | Delete the selected sprite |
| Arrow keys | Move the selected sprite by 1 pixel (Shift: 10 pixels) |
| Escape | Cancel placing a bone or starting an edge (in the bone and edge modes) |

## UI Editor

| Shortcut | Action |
|----------|--------|
| Arrow keys | Move the selected element by 1 unit (Shift: 10 units) |
| Delete | Delete the selected element |
| F | Fit the view |

## Timeline

| Shortcut | Action |
|----------|--------|
| Space | Preview the timeline (when the game is not playing) |
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Delete | Delete the selected item |

## Input Actions editor

| Shortcut | Action |
|----------|--------|
| Ctrl+Z / Ctrl+Y | Undo / Redo |
| Ctrl+S | Save |
| Ctrl+C / Ctrl+V / Ctrl+D | Copy / Paste / Duplicate |
| Delete | Delete the selection |
| F2 | Rename the selected map |

## Curves and Terrain

- In a curve editor, hover the curve and press **F** to frame it, and **Delete** to delete the selected key.
- In the Terrain panel, `[` and `]` change the brush size, and Ctrl+Z / Ctrl+Y undo and redo the last strokes.

## Tile Palette

The painting keys (B, U, G, D, I, [ ], - =, 1-9 ...) are listed in [2D, Tilemaps & Grids](19-2DAndTilemaps.md#the-tile-palette).
