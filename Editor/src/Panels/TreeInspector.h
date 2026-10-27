#pragma once

#include "Scene/Entity.h"

namespace Conqueror::Editor
{
    // The lower part of the Tree component (ComponentRegistry ExtraInspector): a group hierarchy like Unity's Tree
    // Creator (trunk, branches, leaves), adding / duplicating / deleting groups and the selected group's Distribution
    // / Geometry / Shape settings
    void DrawTreeInspector(Entity entity);
}
