# Scripting examples

The same small script in every scripting language.

ConquerorScript:

```
using nativebridge;

script PlayerController : ConquerorScript
{
    [Header("Movement")]
    [Tooltip("Units per second")]
    [Range(1, 20)]
    public float moveSpeed = 5.0;

    func Start() { LogInfo("Player ready"); }

    func Update(dt)
    {
        // IsKeyPressed = held, IsKeyDown = pressed this frame, IsKeyUp = released this frame
        var move = 0.0;
        if (IsKeyPressed(Key.A)) { move = -1.0; }
        if (IsKeyPressed(Key.D)) { move = 1.0; }
        var v = GetLinearVelocity();
        SetLinearVelocity(move * moveSpeed, v.y, v.z);
        if (IsKeyDown(Key.Space)) { AudioPlayOneShot("Assets/Audio/jump.wav"); }
    }

    func OnCollisionEnter(other, name) { LogInfo("Hit " + name); }
}
```

LuaQ:

```lua
enum Mode { Idle, Spin }

class Spinner extends Mover
    speed = 90.0                        -- shown in the Inspector

    function Update(dt: number)
        local r = GetRotation()
        SetRotation(r.x, r.y + self.speed * dt, r.z)
        self.target?.Ping()                    -- optional chaining
        local name = self.label ?? "spinner"   -- nil coalescing
    end

    async function Blink()
        await 0.5                              -- coroutine task, resumed by the engine
        SetVisible(false)
    end
end                                     -- the class named like the file is returned automatically
```

C#:

```csharp
using Conqueror;
using static Conqueror.NativeBridge;

public class Orbiter : ScriptBehaviour
{
    [Range(0, 20)] public float speed = 2f;

    void Update(float dt)
    {
        var r = GetRotation();
        SetRotation(r.x, r.y + speed * dt, r.z);
    }
}
```

Python:

```python
from nativebridge import *

class Spinner:
    speed = 90.0          # shown in the Inspector
    _angle = 0.0          # names starting with _ stay hidden

    def update(self, dt):
        self._angle += self.speed * dt
        SetRotation(0, self._angle, 0)
```

Java:

```java
import conqueror.*;
import static conqueror.NativeBridge.*;

public class Walker extends ScriptBehaviour {
    @Range(min = 0, max = 10) public float speed = 2f;     // shown in the Inspector

    public void start() { Debug.log("ready"); }

    public void update(float dt) {
        Value p = GetPosition();
        SetPosition(p.x() + speed * dt, p.y(), p.z());
    }
}
```

C++:

```cpp
#include <Conqueror/Script.h>
#include "NativeBridge.g.h"

class Rotator : public cq::Script
{
    CQ_SCRIPT_CLASS(Rotator)
public:
    CQ_FIELD_RANGE(float, speed, 90.0f, 0, 360)
    void Update(float dt) override
    {
        cq::Value r = cq::GetRotation();
        cq::SetRotation(r.x(), r.y() + speed * dt, r.z());
    }
    void PlayBtn(float value, const char* kind) { cq::Log(kind); }
    CQ_METHOD(PlayBtn)
};
CQ_SCRIPT(Rotator)
```

C:

```c
#include <conqueror.h>
#include "nativebridge.h"            // every engine function as a macro

typedef struct Spinner {
    CQ_OBJECT;                       // must be the first member (holds the entity id)
    float speed;
    int ticks;
    char label[64];                  // string fields are fixed-size char arrays
} Spinner;

static void Spinner_Update(Spinner* self, const cq_value* args, int argc)
{
    float dt = cq_arg_float(args, argc, 0);
    cq_value r = GetRotation();
    SetRotation(r.x, r.y + self->speed * dt, r.z);
    self->ticks++;
}

CQ_FIELDS(Spinner,
    CQ_RANGE(Spinner, speed, 90, 0, 360),         // slider in the Inspector
    CQ_INT(Spinner, ticks, 0),
    CQ_STRING(Spinner, label, "spin"))
CQ_METHODS(Spinner, CQ_ON(Spinner, Update))
CQ_CLASS(Spinner)
```

Rust:

```rust
use crate::conqueror::*;
use crate::nativebridge::*;

script! {
    pub struct Spinner {
        #[range(0.0, 360.0)] speed: f32 = 90.0,   // Inspector fields with defaults
        ticks: i32 = 0,
        label: String = String::from("spin"),
    }
    methods [PlayBtn]                              // extra engine / UI events, handled in on_message
}

impl Script for Spinner {
    fn update(&mut self, dt: f32) {
        let r = cq!(GetRotation);                  // cq!(Function, args...) converts Rust values
        cq!(SetRotation, r.x(), r.y() + (self.speed * dt) as f64, r.z());
        self.ticks += 1;
    }
    fn on_message(&mut self, name: &str, args: &[Value]) -> bool {
        if name == "PlayBtn" { log(format!("clicked {}", args.len())); return true; }
        false
    }
}
```

Zig:

```zig
const std = @import("std");
const cq = @import("conqueror.zig");
const nb = @import("nativebridge.zig");

pub const Spinner = struct {
    speed: f32 = 90.0,                             // every public field with a default is an Inspector field
    ticks: i32 = 0,
    label: cq.String = cq.String.init("spin"),

    pub fn update(self: *Spinner, dt: f32) void {
        const r = nb.GetRotation(.{});
        _ = nb.SetRotation(.{ r.x(), r.y() + self.speed * dt, r.z() });
        self.ticks += 1;
    }
};
```

More in [Scripting](Learn/06-Scripting.md) and [Native scripting](Learn/08-NativeScripting.md).
