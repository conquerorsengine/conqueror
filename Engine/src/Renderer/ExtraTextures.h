#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <map>
#include <string>

// Texture 2D Array, Volume Texture and Cube Render Target assets (OpenGL textures) and Material Parameter Collection.
// Shader Graph nodes sample them; the Scene Capture Cube component draws into the cube target.
namespace Conqueror
{
    struct SceneCaptureCubeComponent
    {
        std::string Target;           // .cqcubert
        float Interval = 0.0f;        // 0: once at game start, >0: every this many seconds

        // Runtime
        float Timer = 0.0f;
        bool Captured = false;
    };

    namespace ExtraTextures
    {
        // OpenGL texture name; rebuilt when the file changes. 0: could not be built
        CQ_API uint32_t TextureArray(const std::string& path);
        CQ_API uint32_t Volume(const std::string& path);
        CQ_API uint32_t Cube(const std::string& path, int* size = nullptr);
        CQ_API void Shutdown();
        void RegisterComponents();
    }

    namespace MaterialParameterCollections
    {
        CQ_API bool GetScalar(const std::string& path, const std::string& name, float& out);
        CQ_API bool GetVector(const std::string& path, const std::string& name, glm::vec4& out);
        CQ_API void SetScalar(const std::string& path, const std::string& name, float value);
        CQ_API void SetVector(const std::string& path, const std::string& name, const glm::vec4& value);
        CQ_API void ResetOverrides();
        // Remove a single override (the value goes back to the asset's)
        CQ_API void ClearOverride(const std::string& path, const std::string& name);
    }
}
