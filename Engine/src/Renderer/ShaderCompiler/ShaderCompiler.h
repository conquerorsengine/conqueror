#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace Conqueror
{
    enum class ShaderStage : int { Vertex = 0, Fragment, Geometry, Compute, TessControl, TessEvaluation };

    struct ShaderUniformInfo
    {
        std::string Name;
        std::string Type;          // "float", "vec3", "sampler2D", "Material" ...
        uint32_t ArraySize = 1;
        bool IsSampler = false;
        bool IsBlock = false;      // a uniform block (UBO)
        int Binding = -1;
        uint32_t Size = 0;         // bytes (blocks)
        int StageMask = 0;         // 1 << ShaderStage
    };

    struct ShaderReflection
    {
        std::vector<ShaderUniformInfo> Uniforms;
        uint32_t InstructionCount = 0;   // SPIR-V word count (an indicator of complexity)
    };

    // The GLSL -> SPIR-V (glslang) -> target language (SPIRV-Cross) pipeline. The OpenGL back end
    // uses cross-compiled GLSL 450; the same SPIR-V is later given directly to Vulkan, as HLSL to
    // DirectX and as MSL to Metal.
    class CQ_API ShaderCompiler
    {
    public:
        struct Settings
        {
            bool Enabled = true;                 // turned off with CQ_SHADER_SPIRV=0
            bool UseCache = true;
            std::filesystem::path CacheDirectory;  // <working directory>/Cache/ShaderCache if empty
        };

        struct Stats
        {
            uint32_t Compiled = 0;
            uint32_t CacheHits = 0;
            uint32_t Fallbacks = 0;
        };

        static void Init();
        static void Shutdown();
        static Settings& GetSettings();
        static const Stats& GetStats();

        // Compile + link all stages together (interface matching between stages). outGLSL: the
        // cross-compiled sources for OpenGL. false and errors on failure.
        static bool CompileForOpenGL(const std::map<ShaderStage, std::string>& sources, const std::string& name,
                                     std::map<ShaderStage, std::string>& outGLSL, ShaderReflection* reflection, std::string& errors,
                                     std::map<ShaderStage, std::vector<uint32_t>>* outSpirv = nullptr);

        // vulkanRelaxed: produces Vulkan SPIR-V; loose uniforms are gathered into the "CQ_Globals" block
        // (Vulkan directly, HLSL for DirectX and MSL for Metal are produced from this SPIR-V)
        // The relaxed Vulkan compile of the GL translation layers: WebGPU (Tint) accepts at most SPIR-V 1.3 / Vulkan 1.1
        static void SetRelaxedTargetVulkan11(bool enabled);
        // A GPU limited to 16 textures per stage (the WebGPU default, WebGL 2, many mobile GPUs): CQ_TEXTURE_BUDGET_16 is defined (PBR
        // does not sample the reflection probe / APV / dynamic GI / planar reflection). Automatic in OpenGL
        // (GL_MAX_TEXTURE_IMAGE_UNITS)
        static void SetTextureBudget16(bool enabled);
        static bool IsTextureBudget16();
        // The number of texture slots of the 2D batch draw (the light texture is one more unit): the per-stage texture limit - 1,
        // at most 31. If not 31, CQ_2D_SLOTS is defined for the shaders (Metal has 31 textures per stage: 30 slots). In OpenGL from
        // GL_MAX_TEXTURE_IMAGE_UNITS
        static void Set2DTextureSlots(uint32_t slots);
        static uint32_t Get2DTextureSlots();
        // Graphics APIs with 16 samplers per stage (Direct3D 11 / 12, Metal, many Vulkan devices): the 2D batch draw's texture slots share a
        // sampler in groups of this many neighbouring slots (GLEmu::kSamplerGroup); Renderer2D puts only textures with the same filter and
        // wrap mode (Texture::GetSamplerKey) into one group. 0: every slot has its own sampler (OpenGL, Vulkan devices with enough samplers)
        static void Set2DSamplerGroup(uint32_t slots);
        static uint32_t Get2DSamplerGroup();
        static bool CompileToSPIRV(const std::map<ShaderStage, std::string>& sources, const std::string& name,
                                   std::map<ShaderStage, std::vector<uint32_t>>& outSpirv, std::string& errors, bool vulkanRelaxed = false);
        static bool CrossCompile(const std::vector<uint32_t>& spirv, const std::string& language, std::string& out, std::string& errors);
        static void Reflect(const std::vector<uint32_t>& spirv, ShaderStage stage, ShaderReflection& reflection);

        static std::string Disassemble(const std::vector<uint32_t>& spirv);
        static const char* StageName(ShaderStage stage);
    };
}
