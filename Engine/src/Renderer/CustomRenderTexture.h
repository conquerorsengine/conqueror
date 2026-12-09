#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>

namespace Conqueror
{
    class RenderTargetTexture;

    // Custom Render Texture (Unity Custom Render Texture): a texture whose contents a shader updates (every frame, at load or
    // on request). The previous frame is given to the shader (double buffer): water ripples, burning, simulation, a procedural
    // pattern. Dragged into any texture slot (material, sprite, UI, Billboard ...).
    //
    // The shader file (.glsl) writes only this function:  vec4 Update(vec2 uv)
    // Ready variables: u_Time, u_DeltaTime, u_Resolution, u_FrameCount, sampler2D u_SelfTexture (the previous frame),
    // sampler2D u_InitTexture.
    struct CustomRenderTextureAsset
    {
        int Width = 256, Height = 256;
        std::string Shader;            // project-relative .glsl
        int UpdateMode = 1;            // 0 OnLoad, 1 Realtime, 2 OnDemand
        float UpdatePeriod = 0.0f;     // Realtime: seconds (0 = every frame)
        glm::vec4 InitColor{ 0.0f, 0.0f, 0.0f, 1.0f };
        std::string InitTexture;       // InitColor if empty
        bool DoubleBuffered = true;
        bool Repeat = false;           // texture wrapping (edges)
    };

    namespace CustomRenderTextures
    {
        constexpr const char* Extension = ".cqcrt";
        CQ_API bool IsAsset(const std::string& path);
        CQ_API bool Load(const std::string& path, CustomRenderTextureAsset& out);
        CQ_API bool Save(const std::string& path, const CustomRenderTextureAsset& asset);
        // Get the texture (the first time: created and set to the initial value)
        CQ_API std::shared_ptr<RenderTargetTexture> Acquire(const std::string& path);
        // Once every frame (at the start of the scene drawing): Realtime / OnLoad / requested
        // updates
        CQ_API void UpdateAll();
        // OnDemand: update on the next frame; initialize = return to the initial value
        CQ_API void RequestUpdate(const std::string& path, bool initialize = false);
        // The last compile error (the Inspector shows it)
        CQ_API std::string GetError(const std::string& path);
        CQ_API uint64_t GetUpdateCount(const std::string& path);
        CQ_API void Shutdown();
    }
}
