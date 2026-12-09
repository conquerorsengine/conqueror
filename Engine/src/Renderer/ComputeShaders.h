#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace Conqueror
{
    // Compute Shader (Unity ComputeShader): general-purpose computation on the GPU. The file (.comp) is a GLSL compute shader;
    // scripts set its parameters and run it:
    //   ComputeSetTexture("Assets/Noise.comp", "u_Result", "Assets/Noise.cqrt");
    //   ComputeSetFloat("Assets/Noise.comp", "u_Time", Time());
    //   ComputeDispatch("Assets/Noise.comp", 32, 32, 1);
    // A render texture (rgba8) is written to the image2D uniforms; any texture is read through the sampler2D uniforms.
    namespace ComputeShaders
    {
        constexpr const char* Extension = ".comp";
        CQ_API bool SetTexture(const std::string& shader, const std::string& name, const std::string& texturePath);
        CQ_API bool SetFloat(const std::string& shader, const std::string& name, float value);
        CQ_API bool SetInt(const std::string& shader, const std::string& name, int value);
        CQ_API bool SetVector(const std::string& shader, const std::string& name, const glm::vec4& value);
        // Group count (x, y, z); false on failure (GetError)
        CQ_API bool Dispatch(const std::string& shader, int groupsX, int groupsY, int groupsZ);
        CQ_API std::string GetError(const std::string& shader);
        // Compile and reflect (Inspector): the thread group size and the uniform names
        struct Info { bool Compiled = false; glm::ivec3 GroupSize{ 0 }; std::vector<std::pair<std::string, std::string>> Uniforms; std::string Error; };
        CQ_API Info Inspect(const std::string& shader);
        CQ_API void Shutdown();
    }
}
