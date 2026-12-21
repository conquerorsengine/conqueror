#pragma once

namespace Conqueror::Editor::StartupHold
{
    // True while the editor starts and its dock layout is not built yet (the first one or two frames; at most 30). The panels have no real size then (the
    // windows float and grow while the layout settles) and the Scene view / Game view would be drawn at sizes that are never shown, the Game view with its whole
    // temporal warm-up: on the real Windows test machine the first start-up frame spent 7 s building the ImGui and 8 s drawing it. In this time the views are not drawn;
    // they are drawn once at their real size as soon as the layout is built
    inline bool& Flag() { static bool f = false; return f; }
    inline bool Active() { return Flag(); }
}
