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

## Fields and defaults

Every field of these components with the value a new component starts with.

### Player Input

Binds an action map to this player: from an Input Actions asset (Actions slot) or, when the slot is empty, from the project's input settings. Sends On<Action>(value), OnMove(x, y) and OnLook(dx, dy) to this object's scripts. Each player reads its own gamepad.

| Field | Default | Meaning |
|-------|---------|---------|
| Actions | none | Input Actions asset (.cqinputactions). Empty = Project Settings > Input. |
| Default Map | Gameplay | Action map to use (e.g. Player, UI, Vehicle). With an Actions asset, an unknown name uses the asset's first map. |
| Default Scheme | none | Control scheme of the Actions asset (e.g. Keyboard&Mouse, Gamepad). Empty = bindings of every scheme. |
| Player Index (Gamepad) | 0 | -1 = no gamepad. |
| Keyboard & Mouse | true |  |
| Behavior | Send Messages | Send Messages: On<Action> on this object's scripts. Broadcast Messages: also on its children. Options: Send Messages, None (poll from scripts), Broadcast Messages. |
| Generate Move / Look | true | WASD / arrows / left stick -> OnMove, mouse / right stick -> OnLook. |

### Player Input Manager

Local multiplayer: spawns the player prefab when a new gamepad (or the keyboard) presses a button and assigns that device to it.

| Field | Default | Meaning |
|-------|---------|---------|
| Player Prefab | none |  |
| Max Players | 4 |  |
| Join Behavior | Join On Button Press | Options: Join On Button Press, Manual (scripts). |
| Keyboard Player | true |  |
| Players | 0 |  |

### On-Screen Button

Put it on a UI element: while it is pressed, the chosen virtual gamepad button is held down.

| Field | Default | Meaning |
|-------|---------|---------|
| Button | A (South) | Options: A (South), B (East), X (West), Y (North), Left Shoulder, Right Shoulder, Select, Start, Guide, Left Stick Press, Right Stick Press, D-Pad Up, D-Pad Right, D-Pad Down, D-Pad Left. |

### On-Screen Stick

Put it on a UI Image: press and drag it to move it within Movement Range and drive the virtual gamepad's left or right stick. Player Input actions bound to the gamepad stick read it like a real controller.

| Field | Default | Meaning |
|-------|---------|---------|
| Movement Range | 50 |  |
| Control | Left Stick | Options: Left Stick, Right Stick. |

### All Input functions

| Function | Description |
|---|---|
| `ForceFeedbackPlay("Assets/X.cqforcefeedback", gamepad = 0, scale = 1) -> bool` | Plays a gamepad vibration effect. |
| `ForceFeedbackStop(path = null)` | Stops vibration effects. |
| `GetButtonGlyph(spec) -> string` | Texture path of the button icon for the current device. spec: "a", "dpad_up", "key_space", "a\|key_space" or an input action name. |
| `GetButtonLabel(spec) -> string` | Button name for the current device: "A", "Cross", "Space" ... |
| `GetGamepadAxis(pad, axis) -> float` | Raw axis (0 LX, 1 LY, 2 RX, 3 RY, 4 LT, 5 RT). One argument = axis on pad 0. |
| `GetGamepadLeftStick(pad) -> {x, y}` | Left stick (-1..1). |
| `GetGamepadLeftTrigger(pad = 0) -> float` | Left trigger (0..1). |
| `GetGamepadRightStick(pad) -> {x, y}` | Right stick (-1..1). |
| `GetGamepadRightTrigger(pad = 0) -> float` | Right trigger (0..1). |
| `GetGamepadStyle() -> string` | Glyph style shown now: Keyboard, Xbox, PlayStation, Nintendo or SteamDeck (follows the last used device). |
| `GetMouseDelta() -> {x, y}` | Cursor movement since last frame. |
| `GetMousePosition() -> {x, y}` | Cursor position in window pixels. |
| `GetMouseScrollDelta() -> float` | Wheel movement this frame. |
| `GetTouch(index) -> {id, x, y, dx, dy, phase} \| null` | One finger: position and movement in window pixels, phase Began, Moved, Stationary, Ended or Canceled. Two of them make a pinch or a twist. |
| `GetTouchCount() -> int` | Fingers on the screen (phones and tablets); the first one is the left mouse button as well. |
| `GetMouseX() -> float` | Horizontal position of the mouse in the game view. |
| `GetMouseY() -> float` | Vertical position of the mouse in the game view. |
| `GetViewportBoundsMax() -> {x, y}` | Bottom right corner of the view on the screen, in pixels. |
| `GetViewportBoundsMin() -> {x, y}` | Top left corner of the view on the screen, in pixels. |
| `GetViewportSize() -> {x, y}` | Size of the view in pixels. |
| `InputActionCanceled("Jump") -> bool` | True in the frame a Project-wide Actions action was canceled. |
| `InputActionPerformed("Jump") -> bool` | True in the frame a Project-wide Actions action was performed. |
| `InputActionPhase("Jump") -> string` | Phase of a Project-wide Actions action: Waiting, Started, Performed or Canceled. |
| `InputActionStarted("Jump") -> bool` | True in the frame a Project-wide Actions action started. |
| `InputActionVector("Player/Move") -> {x, y}` | 2D value of a Project-wide Actions action (Project Settings > Input). |
| `InputBindAction(context, action, key)` | Binds a key (name or key code) to an action of a context. |
| `InputBindChord(context, action, modifier, key)` | Binds a key together with a modifier key (Ctrl + S) to an action of a context. |
| `InputCreateContext(context, priority)` | Creates an input context (a named set of actions). |
| `InputGetAction("Jump") -> bool` | True while an action is held (Project-wide Actions first, then the project's Input Map). |
| `InputGetActionAxis1D("Throttle") -> float` | 1D value of an action (a 2D action returns its length). |
| `InputGetActionAxis2D("Move") -> {x, y}` | 2D value of an action (WASD / left stick). |
| `InputGetActionState("Jump") -> int` | 0 none, 1 started (pressed this frame), 2 ongoing (held), 3 completed (released this frame), 4 canceled. |
| `InputGetAnyKey() -> string` | Name of a key that is held down now ("None" if no key is): rebinding screens. |
| `InputIsComboTriggered("Name") -> bool` | True in the frame a registered key combo (keys pressed in order within its time window) completed. |
| `InputPopContext()` | Removes the context on top. |
| `InputPushContext(context)` | Puts a context on top of the active ones. |
| `InputSwitchContext(context)` | Makes a context the only active one. |
| `IsGamepadButtonPressed(pad, button) -> bool` | Gamepad button held (0 A, 1 B, 2 X, 3 Y, 4 LB, 5 RB, 6 Back, 7 Start, 8 Guide, 9 LS, 10 RS, 11-14 D-pad up/right/down/left). One argument = button on pad 0. |
| `IsGamepadConnected(pad = 0) -> bool` | True if the gamepad is plugged in. |
| `IsKeyDown(Key.X) -> bool` | True on the frame the key went down. |
| `IsKeyPressed(Key.X) -> bool` | True while the key is held. |
| `IsKeyUp(Key.X) -> bool` | True on the frame the key was released. |
| `IsMouseButtonDown(button) -> bool` | True on the frame the button went down. |
| `IsMouseButtonPressed(button) -> bool` | 0 left, 1 right, 2 middle. |
| `IsMouseButtonUp(button) -> bool` | True in the frame a mouse button is released (0 left, 1 right, 2 middle). |
| `IsSteamDeck() -> bool` | True when running on a Steam Deck. |
| `IsUsingGamepad() -> bool` | True when the player last used a gamepad (false: keyboard / mouse). |
| `IsViewportHovered() -> bool` | True if the mouse is over the view the game is shown in. |
| `PlayerInputCanceled([target,] "Interact") -> bool` | True in the frame the action was canceled (released early, held too long for a Tap). |
| `PlayerInputIndex(target) -> int` | Gamepad assigned to this player (-1 = keyboard only). |
| `PlayerInputLook(target) -> {x, y}` | Look delta from the mouse / right stick of this player. |
| `PlayerInputMove(target) -> {x, y}` | Movement from WASD / arrows / left stick of this player (length <= 1). |
| `PlayerInputPerformed([target,] "Interact") -> bool` | True in the frame the action was performed (e.g. a Hold completed, a Tap was released). |
| `PlayerInputPhase([target,] "Interact") -> string` | Phase of an Input Actions action: Waiting, Started, Performed or Canceled. |
| `PlayerInputPressed([target,] "Jump") -> bool` | True in the frame the action started for this player. |
| `PlayerInputReleased([target,] "Jump") -> bool` | True in the frame the action ended for this player. |
| `PlayerInputStarted([target,] "Interact") -> bool` | True in the frame the action started (e.g. a Hold began). |
| `PlayerInputSwitchMap([target,] "UI") -> bool` | Switches the player's action map (Unity SwitchCurrentActionMap). |
| `PlayerInputSwitchScheme([target,] "Gamepad") -> bool` | Uses only the bindings of this control scheme ("" = all schemes). |
| `PlayerInputValue([target,] "Jump") -> float` | Current value of an action for this Player Input (button 0/1, axis -1..1). |
| `PlayerInputVector([target,] "Move") -> {x, y}` | 2D value of an action (Input Actions asset: composites, sticks, mouse delta). |
| `PlayerJoin(manager, device = -1) -> id` | Spawns a player from the Player Input Manager's prefab for a gamepad (-1 = keyboard). |
| `SetCursorMode(mode)` | 0 normal, 1 hidden, 2 locked (FPS camera). Esc or losing focus releases the lock (the cursor appears in the middle of the game view and the game gets no mouse input); clicking the game view locks it again without passing that click to the game. |
| `SetGamepadVibration(left, right, gamepad = 0)` | Sets the strength (0-1) of a gamepad's two motors. |
| `SetGlyphStyle(style)` | Force a glyph style (auto, keyboard, xbox, playstation, nintendo, deck). |
| `TouchInterfaceActivate("Assets/X.cqtouchinterface") -> bool` | Shows on-screen touch controls. |
| `TouchInterfaceDeactivate()` | Hides the on-screen touch controls. |
| `ViewportScreenToWorld(x, y, planeZ = 0) -> {x, y, z}` | World position under a point of the view on the plane z = planeZ (for 2D games). |


## Related

- [UI](16-UI.md): keyboard / gamepad navigation of menus (Event System).
- [Keyboard Shortcuts](30-Shortcuts.md): the editor's own shortcuts.
