#pragma once

#include "Scene/Entity.h"

#include <string>

namespace Conqueror::Editor::SignalReceiverInspector
{
    // Signal Receiver component: reactions (Signal asset -> target object method)
    void Draw(Entity entity);
    // Signal asset (.cqsignal)
    void DrawAsset(const std::string& path);
}
