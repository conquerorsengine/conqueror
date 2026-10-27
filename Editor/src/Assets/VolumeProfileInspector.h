#pragma once

#include "Scene/Entity.h"

#include <string>

namespace Conqueror::Editor::VolumeProfileInspector
{
    // Inspector of the Volume Profile asset (.cqvolume)
    void DrawAsset(const std::string& path);
    // Below the Post Process Volume component: Profile New / Clone and editing the profile's settings in place (Unity
    // Volume)
    void DrawVolumeExtra(Entity entity);
}
