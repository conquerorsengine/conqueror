#pragma once

#include "Scene/Entity.h"

namespace Conqueror::Editor::GodotNodeInspectors
{
    // Resource Preloader: name + asset list
    void DrawResourcePreloader(Entity entity);
    // Shader Globals Override: the collection's parameters and the overriding values
    void DrawShaderGlobalsOverride(Entity entity);
    // Status Indicator: menu items
    void DrawStatusIndicator(Entity entity);
}
