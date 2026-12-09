#pragma once

#include "Core/Base/Base.h"

#include <string>

// View mode shortcuts during the game (like Unreal's "view mode" shortcuts that work while playing in the editor and in a Development
// build): F1 wireframe, F2 unlit, F3 normal (lit), F4 lighting only. They work while playing in the editor's Game view and in a game
// built with Development Build; not in the final game (Development Build off). Shift+F1 keeps releasing the mouse.
namespace Conqueror::GameViewModes
{
    enum class Mode : int { Lit = 0, Wireframe, Unlit, LightingOnly };

    CQ_API Mode Current();
    CQ_API void Set(Mode mode);
    CQ_API const char* Name(Mode mode);
    // Changes the mode if F1-F4 was pressed this frame (true: changed)
    CQ_API bool HandleHotkeys();
    // Applies the mode to the renderer before the game scene is drawn, restores the default after drawing (the Scene view
    // is not affected)
    CQ_API void BeginScene();
    CQ_API void EndScene();
    // In the debug views (unlit, lighting only) the effects other than tone mapping are misleading: off
    CQ_API bool PostEffectsAllowed();
    // Text to show on screen for a short time ("View Mode: Wireframe (F1)"); empty once it expires
    CQ_API std::string Banner();
}
