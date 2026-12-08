#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>

// Unity "Skybox" component: a sky for one camera. It only changes that camera's background; the
// ambient light and reflections keep coming from the scene's sky.
namespace Conqueror
{
    class Cubemap;

    struct CameraSkyboxComponent
    {
        std::string Skybox;               // HDR / panorama image (equirectangular)
        float Exposure = 1.0f;
        glm::vec3 Tint{ 1.0f };
        // Runtime
        std::shared_ptr<Cubemap> Loaded;
        std::string LoadedSkybox;
    };

    namespace CameraSkybox
    {
        // The loaded cube map (reloaded when the path changes); nullptr if none
        CQ_API std::shared_ptr<Cubemap> Resolve(CameraSkyboxComponent& component);
    }

    void RegisterCameraSkyboxComponents();
}
