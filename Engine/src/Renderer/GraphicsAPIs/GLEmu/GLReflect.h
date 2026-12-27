#pragma once

// The shared shader reflection of the GL translation layers (DxGL, D12GL, MtlGL). See
// GLReflect.cpp.

#include <glad/glad.h>

#include "GLEmuCommon.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror::GLEmu
{
    struct UniformSlot
    {
        std::string Name;
        uint32_t Offset = 0;
        GLenum Type = GL_FLOAT;
        uint32_t MatrixStride = 16;
        int Sampler = -1;
        int SamplerElement = 0;
        int Image = -1;                  // the Images index if it is an image uniform (the value is the image unit)
        uint32_t ArrayStride = 0;
        int ArrayRemaining = 1;
    };

    struct SamplerBinding
    {
        std::string Name;
        uint32_t Register = 0;                           // texture register (and the sampler — the same if not shared)
        uint32_t SamplerRegister = 0;
        uint32_t Count = 1;
        bool SharedSampler = false;                      // a large array: separate textures, a single sampler (or one per group)
        std::vector<uint32_t> GroupRegisters;            // a large array with a sampler per SamplerGroup elements: their registers
        uint32_t SamplerGroup = 0;                       // (0: SamplerRegister for the whole array)
        uint32_t Groups() const { return SamplerGroup ? (uint32_t)GroupRegisters.size() : 1u; }
        uint32_t GroupOf(uint32_t element) const { return SamplerGroup ? element / SamplerGroup : 0u; }
        uint32_t GroupRegister(uint32_t group) const { return SamplerGroup ? GroupRegisters[group] : SamplerRegister; }
        int FixedSampler = -1;                           // an engine texture: the group's fixed-state sampler (GLEmu::FixedSamplerKind)
        GLenum Target = GL_TEXTURE_2D;
        bool Shadow = false;
        bool Integer = false;
        std::vector<int> Units;
    };

    struct BlockBinding
    {
        std::string Name;
        uint32_t Register = 0;                           // constant buffer register
        uint32_t GLBinding = 0;
        uint32_t Size = 0;
    };

    struct VertexInput
    {
        int Location = 0;
        bool Integer = false;
        uint32_t Components = 4;
        std::string Name;
    };

    struct ResourceLimits
    {
        uint32_t ConstantBuffers = 14;
        uint32_t Resources = 128;
        uint32_t Samplers = 16;
        uint32_t UnorderedAccess = 8;                    // compute: storage image + block (D3D11 cs_5_0: 8 UAVs)
        const char* ApiName = "GPU";
    };

    struct ShaderSource
    {
        GLenum Type = 0;
        const std::string* Source = nullptr;
    };

    // Register layout: constant buffers 0.. (blocks, then CQ_Globals); combined samplers texture = sampler register;
    // separate textures / samplers (large arrays) after them. All in set 0, SPIR-V Binding = register.
    struct ReflectedProgram
    {
        std::vector<UniformSlot> Uniforms;
        std::unordered_map<std::string, int> UniformByName;
        std::vector<SamplerBinding> Samplers;
        std::vector<BlockBinding> Blocks;
        std::vector<VertexInput> Inputs;
        uint32_t ColorOutputs = 1;
        uint32_t ColorOutputMask = 1;
        int GlobalsRegister = -1;
        uint32_t GlobalsSize = 0;
        std::vector<uint8_t> Globals;                    // initial values (uniform x = ...;) were written
        std::vector<uint32_t> VertexSpirv, FragmentSpirv;
        // Compute program (307): a single compute stage. Images (image2D) and storage blocks (std430) take the UAV registers in
        // order u0.. (D3D: register(u#); the Metal back end moves the images to texture and the blocks to buffer indices)
        bool Compute = false;
        uint32_t LocalSize[3] = { 1, 1, 1 };
        std::vector<uint32_t> ComputeSpirv;
        std::vector<ImageBinding> Images;
        std::vector<StorageBlockBinding> StorageBlocks;
        uint32_t TextureRegisters = 0;                   // the number of sampled texture registers (t0..)
        int AccelStructRegister = -1;                    // 316: the acceleration structure of the hardware ray query (u_TLAS; t#, DXR / Metal RT)
    };

    bool ReflectProgram(const std::vector<ShaderSource>& shaders, const ResourceLimits& limits, ReflectedProgram& out, std::string& log);

    // Would a program stay within Direct3D 11's registers (16 samplers for its stages together, 128 textures, 14 constant buffers)? Answered on every system, so a
    // program that only fails on Windows is found by the tests on Linux ("gpu compile_all_shaders direct3d11").
    // log: why not (" exceeds ": the limit; anything else: the program could not be translated)
    CQ_API bool FitsDirect3D11(const std::string& vertex, const std::string& fragment, std::string& log);

    // The GL parameters of the fixed-state shared sampler (in the layer's texture type; it becomes a sampler through the same path as
    // GetSampler(params, ...)). The states are the same as the GL parameters the engine sets these textures up with (GLShaderUtil.h
    // EngineGroupedSamplers)
    template <class TextureT>
    const TextureT& FixedSamplerParams(int kind)
    {
        // Built in place (the layers' texture types may not be copyable); only the sampler fields are used, no GPU resource
        static TextureT s_Linear, s_Trilinear;
        static const bool s_Init = [] {
            s_Linear.MinFilter = GL_LINEAR;
            s_Linear.MagFilter = GL_LINEAR;
            s_Linear.WrapS = s_Linear.WrapT = s_Linear.WrapR = GL_CLAMP_TO_EDGE;
            s_Trilinear.MinFilter = GL_LINEAR_MIPMAP_LINEAR;
            s_Trilinear.MagFilter = GL_LINEAR;
            s_Trilinear.WrapS = s_Trilinear.WrapT = s_Trilinear.WrapR = GL_CLAMP_TO_EDGE;
            return true;
        }();
        (void)s_Init;
        return kind == 1 ? s_Trilinear : s_Linear;
    }

    // ── A draw that reads the depth it is tested against (soft particles, trails, water) ──
    // The shader samples the depth texture of the bound framebuffer while the draw only tests it. OpenGL and Vulkan allow this when the draw
    // writes no depth; the other APIs need the depth bound read only (Direct3D, WebGPU) or a copy of it (Metal). Without that the shader read an
    // empty texture and the particles were invisible
    template <typename StateT>
    bool WritesDepthStencil(const StateT& s)
    {
        return (s.DepthTest && s.DepthMask) || (s.StencilTest && (s.StencilWriteMask & 0xFF));
    }

    template <typename StateT, typename ProgramT>
    bool Samples2D(const StateT& s, const ProgramT& p, uint32_t texture)
    {
        if (!texture)
            return false;
        for (const auto& b : p.Samplers)
        {
            if (b.Target != GL_TEXTURE_2D)
                continue;
            for (uint32_t e = 0; e < (uint32_t)b.Count; ++e)
            {
                const int unit = e < b.Units.size() ? b.Units[e] : 0;
                if (s.Tex2D[(size_t)(unit < 0 ? 0 : unit > 63 ? 63 : unit)] == texture)
                    return true;
            }
        }
        return false;
    }
}
