#pragma once

#if defined(CQ_D3D11_ENABLED) || defined(CQ_D3D12_ENABLED)

// The shared parts of the Direct3D 11 (DxGL) and Direct3D 12 (D12GL) translation layers:
//  * GLSL -> SPIR-V -> HLSL -> DXBC translation and reflection (uniform slots, samplers, blocks, inputs)
//  * GL internal format -> DXGI format, texel conversions (upload / read-back / clear value)
//  * GL sampler parameters -> a D3D sampler description (the D3D11 and D3D12 descriptions are the same field by field)

#ifndef NOMINMAX
    #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dxgiformat.h>

#include <glad/glad.h>

#include "../../GLEmu/GLReflect.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace Conqueror::DXCommon
{
    using GLEmu::UniformSlot;
    using GLEmu::SamplerBinding;
    using GLEmu::BlockBinding;
    using GLEmu::VertexInput;
    using GLEmu::ShaderSource;
    using ShaderLimits = GLEmu::ResourceLimits;

    // Reflection (GLEmu) + DXBC (vs_5_0 / ps_5_0)
    struct TranslatedProgram : GLEmu::ReflectedProgram
    {
        std::vector<uint8_t> VS, PS;
        std::vector<uint8_t> CS;                     // compute program (307): cs_5_0
        double ReflectMs = 0.0, CrossMs = 0.0, CompileMs = 0.0;   // where the time of a translation went (logged for a slow link): source patching + SPIR-V + reflection / SPIRV-Cross / HLSL compiler or its cache
    };

    // Translates a GLSL vertex + fragment shader into HLSL and compiles it; id is only for the dump
    // file name
    bool TranslateProgram(const std::vector<ShaderSource>& shaders, uint64_t id, const ShaderLimits& limits, TranslatedProgram& out, std::string& log);
    // HLSL -> DXBC (d3dcompiler_47)
    bool CompileHLSL(const std::string& source, const char* name, const char* entry, const char* target, std::vector<uint8_t>& out, std::string& errors, bool strict = false);
    // 316: could the DXIL compiler (dxcompiler.dll) be found at run time; HLSL -> DXIL (e.g. cs_6_5: inline ray queries)
    bool HasDXC();
    bool CompileDXC(const std::string& source, const wchar_t* target, std::vector<uint8_t>& out, std::string& errors);

    // ── Formats ──
    struct FormatInfo
    {
        DXGI_FORMAT Resource = DXGI_FORMAT_R8G8B8A8_UNORM;
        DXGI_FORMAT SRV = DXGI_FORMAT_R8G8B8A8_UNORM;
        DXGI_FORMAT RTV = DXGI_FORMAT_R8G8B8A8_UNORM;
        DXGI_FORMAT DSV = DXGI_FORMAT_UNKNOWN;
        bool Depth = false, Stencil = false, Integer = false;
    };
    FormatInfo FormatOf(GLenum internalFormat);
    uint32_t TexelBytes(DXGI_FORMAT resourceFormat);
    uint32_t MaxLevels(uint32_t w, uint32_t h);

    // Converts GL source data into DXGI rows. Returns data if no conversion is needed, fills staging if it is.
    const uint8_t* ConvertUpload(DXGI_FORMAT dst, int w, int h, GLenum format, GLenum type, const void* data, int unpackRowLength, int unpackAlignment,
                                 std::vector<uint8_t>& staging, size_t& pitch);
    // Writes DXGI rows (src, srcPitch; the first texel = (0,0)) in the GL format
    void ConvertReadback(DXGI_FORMAT src, const uint8_t* data, size_t srcPitch, int w, int h, GLenum format, GLenum type, void* out, int packAlignment);
    // glClearTexImage data -> colour / depth + stencil
    void ParseClearValue(bool depth, bool integer, GLenum format, GLenum type, const void* data, float color[4], float& depthValue, uint8_t& stencil);

    // ── Sampler ──
    struct SamplerDesc
    {
        UINT Filter = 0;
        UINT AddressU = 1, AddressV = 1, AddressW = 1;   // 1 = WRAP
        float MipLODBias = 0.0f;
        UINT MaxAnisotropy = 1;
        UINT ComparisonFunc = 4;                         // LESS_EQUAL
        float BorderColor[4] = { 0, 0, 0, 0 };
        float MinLOD = 0.0f, MaxLOD = 0.0f;
        uint64_t Key = 0;
    };
    SamplerDesc MakeSamplerDesc(GLenum minFilter, GLenum magFilter, GLenum wrapS, GLenum wrapT, GLenum wrapR, GLenum compareFunc, float maxAnisotropy, float minLod,
                                float maxLod, float lodBias, const float borderColor[4], bool integer, bool comparison);

    template <typename T>
    SamplerDesc MakeSamplerDesc(const T& p, bool integer, bool comparison)
    {
        return MakeSamplerDesc(p.MinFilter, p.MagFilter, p.WrapS, p.WrapT, p.WrapR, p.CompareFunc, p.MaxAnisotropy, p.MinLod, p.MaxLod, p.LodBias, p.BorderColor,
                               integer, comparison);
    }

    // GL comparison function -> D3D_COMPARISON (the D3D11 and D3D12 values are the same)
    UINT CompareFunc(GLenum f);
}

#endif
