# Input
<!-- icon: input | summary: Keys, mouse and gamepads, the Input Map and Input Actions assets, Player Input for local multiplayer, touch controls, rebinding and the input script API. -->

## Reading keys and the mouse directly

```
if (IsKeyDown("Space")) { print("jump"); }    // the frame the key went down
if (IsKeyPressed("Shift")) { speed = 8.0; }   // while it is held
var m = GetMouseDelta();                       // mouse movement this frame
```

| Function | What it does |
|----------|--------------|
| `IsKeyDown / IsKeyPressed / IsKeyUp(key)` | Went down this frame / is held / went up this frame |
| `IsMouseButtonDown / IsMouseButtonPressed(button)` | Mouse buttons (0 left, 1 right, 2 middle) |
| `GetMousePosition()`, `GetMouseDelta()`, `GetMouseScrollDelta()` | The cursor, its movement, the wheel |
| `SetCursorMode(mode)` | 0 normal, 1 hidden, 2 locked (FPS camera); Escape or losing focus frees a locked cursor |
| `IsGamepadConnected(pad)`, `IsGamepadButtonPressed(pad, button)` | Gamepads |
| `GetGamepadLeftStick / GetGamepadRightStick(pad)`, `GetGamepadLeftTrigger / GetGamepadRightTrigger(pad)` | Sticks and triggers |
| `IsUsingGamepad()`, `GetGamepadStyle()` | Which device the player uses now (for button prompts) |

## Actions instead of keys

Name what the player does ("Jump", "Move", "Fire") and bind keys, mouse buttons and gamepad controls to it, so the game works with
every device and players can rebind.

### The Input Map (Project Settings > Input)

Every project has an input map. It starts as a copy of the engine's default map; any change makes a project copy (saved in the
project file), and **Reset To Engine Defaults** goes back. Scripts read its actions by name:

| Function | What it does |
|----------|--------------|
| `InputGetAction("Jump")` | True while the action is held |
| `InputGetActionState("Jump")` | 0 none, 1 started (pressed this frame), 2 ongoing, 3 completed (released this frame), 4 canceled |
| `InputGetActionAxis1D("Throttle")`, `InputGetActionAxis2D("Move")` | Axis values (WASD / sticks) |
| `InputGetAnyKey()` | The name of a key held down now ("None" if none): rebinding screens |

### Input Actions assets

**Content Browser > Create > Input > Input Actions** (`.cqinputactions`, like Unity Input Actions or Unreal Input Actions with a
Mapping Context) holds action maps, actions and their keyboard / mouse / gamepad bindings. Double-click it to edit it in the Input
Actions editor.

- **Project-wide Actions** (Project Settings > Input > Actions Asset, or **Create Project-wide Actions**): global queries read this
  asset first; actions it does not have fall back to the Input Map. Scripts: `InputActionStarted / InputActionPerformed /
  InputActionCanceled / InputActionPhase("Jump")` and `InputActionVector("Player/Move")`.
- **Player Input** component: binds an action map to one player (the Actions slot, or the project's input settings when empty). It
  sends `On<Action>(value)`, `OnMove(x, y)` and `OnLook(dx, dy)` to the object's scripts. Scripts: `PlayerInputPressed`,
  `PlayerInputValue`, `PlayerInputVector`, `PlayerInputMove`, `PlayerInputLook`, `PlayerInputSwitchMap` ("UI" while a menu is open),
  `PlayerInputSwitchScheme` ("Gamepad").

## Local multiplayer

The **Player Input Manager** spawns the player prefab when a new gamepad (or the keyboard) presses a button and gives that device to
it; `PlayerInputIndex(target)` tells which gamepad a player uses and `PlayerJoin(manager)` adds a player from a script.

## Touch screens

**On-Screen Stick** (on a UI Image: drag it to drive the virtual gamepad's left or right stick) and **On-Screen Button** (on a UI
element: holds a virtual gamepad button while pressed) let touch players use the same actions as gamepad players. A Touch Interface
asset groups them: `TouchInterfaceActivate("Assets/X.cqtouchinterface")`.

The first finger is the left mouse button as well, so a game made for the mouse works on a phone. For gestures read the fingers themselves:

| Function | What it does |
|----------|--------------|
| `GetTouchCount()` | How many fingers are on the screen |
| `GetTouch(index)` | `{id, x, y, dx, dy, phase}`: position and movement in window pixels; the phase is Began, Moved, Stationary, Ended or Canceled |

Pinch: the distance between `GetTouch(0)` and `GetTouch(1)` this frame divided by the distance in the last frame (`x - dx`, `y - dy`). The
Augmented Reality template resizes and rotates furniture this way (`ARPlacement.cqs`, `Gesture`).

## Button prompts and rumble

`GetButtonLabel(spec)` and `GetButtonGlyph(spec)` return the text or glyph of a binding for the current device (`SetGlyphStyle`
chooses the style); `ForceFeedbackPlay("Assets/X.cqforcefeedback", gamepad)` plays a rumble pattern.

The full list: [Scripting API](../Reference/ScriptingAPI.md#input).

## Related

- [UI](16-UI.md): keyboard / gamepad navigation of menus (Event System).
- [Keyboard Shortcuts](30-Shortcuts.md): the editor's own shortcuts.
