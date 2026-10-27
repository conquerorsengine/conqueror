#pragma once

#include <string>

namespace Conqueror::Editor::ParticleAssetInspector
{
    // Particle System asset (.cqparticle): the same settings as the Particle System component
    bool IsParticleAsset(const std::string& path);
    void Draw(const std::string& path);
}
