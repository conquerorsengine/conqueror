#ifdef CQ_D3D11_ENABLED

// The GLSL -> HLSL -> DXBC translation and reflection are in the shared layer
// (DirectX/Common/DxShaderTranslate.cpp); here only the D3D11 shader objects and the globals constant
// buffer are created.

#include "DxGL.h"
#include "Core/Logging/Log.h"
#include "Core/Debug/StartupTrace.h"

#include <d3dcompiler.h>

#include <chrono>

namespace Conqueror::DxGL
{
    using DX::Core;

    void DestroyProgram(Program& p)
    {
        SafeRelease(p.VS);
        SafeRelease(p.PS);
        SafeRelease(p.CS);
        SafeRelease(p.GlobalsBuffer);
        for (auto& [k, l] : p.InputLayouts)
            if (l) l->Release();
        p.InputLayouts.clear();
        p.VSBytecode.clear();
    }

    bool LinkProgram(Program& p)
    {
        auto& c = Ctx();
        auto& core = Core::Get();
        DestroyProgram(p);
        p.Linked = false;
        p.Log.clear();
        const auto linkStart = std::chrono::steady_clock::now();

        std::vector<DXCommon::ShaderSource> shaders;
        for (uint32_t name : p.Shaders)
            if (auto it = c.ShaderObjects.find(name); it != c.ShaderObjects.end())
                shaders.push_back({ it->second->Type, &it->second->Source });
        DXCommon::ShaderLimits limits;
        limits.ConstantBuffers = D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT;
        limits.Resources = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;
        limits.Samplers = D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT;
        limits.UnorderedAccess = D3D11_PS_CS_UAV_REGISTER_COUNT;
        limits.ApiName = "Direct3D 11";
        DXCommon::TranslatedProgram tp;
        if (!DXCommon::TranslateProgram(shaders, c.NextProgramId, limits, tp, p.Log))
            return false;
        const auto translatedAt = std::chrono::steady_clock::now();   // the log of a slow link splits the time: translation (+ shader cache) / Direct3D objects

        p.Uniforms = std::move(tp.Uniforms);
        p.UniformByName = std::move(tp.UniformByName);
        p.Samplers = std::move(tp.Samplers);
        p.Blocks = std::move(tp.Blocks);
        p.Inputs = std::move(tp.Inputs);
        p.ColorOutputs = tp.ColorOutputs;
        p.ColorOutputMask = tp.ColorOutputMask;
        p.GlobalsRegister = tp.GlobalsRegister;
        p.GlobalsSize = tp.GlobalsSize;
        p.Globals = std::move(tp.Globals);
        p.GlobalsDirty = true;
        p.IsCompute = tp.Compute;
        for (int k = 0; k < 3; ++k)
            p.LocalSize[k] = tp.LocalSize[k];
        p.Images = std::move(tp.Images);
        p.StorageBlocks = std::move(tp.StorageBlocks);

        if (p.IsCompute)
            core.Device()->CreateComputeShader(tp.CS.data(), tp.CS.size(), nullptr, &p.CS);
        else
        {
            core.Device()->CreateVertexShader(tp.VS.data(), tp.VS.size(), nullptr, &p.VS);
            core.Device()->CreatePixelShader(tp.PS.data(), tp.PS.size(), nullptr, &p.PS);
        }
        p.VSBytecode = std::move(tp.VS);
        if (p.GlobalsRegister >= 0)
        {
            D3D11_BUFFER_DESC bd{};
            bd.ByteWidth = (UINT)p.Globals.size();
            bd.Usage = D3D11_USAGE_DYNAMIC;
            bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            core.Device()->CreateBuffer(&bd, nullptr, &p.GlobalsBuffer);
        }
        {
            // 0.59.3 diagnosis: a link (the translation or the shader cache, the creation of the Direct3D shader objects) over 30 ms
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - linkStart).count();
            static double s_TotalMs = 0.0;
            s_TotalMs += ms;
            if (ms > 30.0)
                StartupTrace::Mark("  shader link " + (p.Label.empty() ? std::to_string(c.NextProgramId) : p.Label) + " " + std::to_string((int)ms) + " ms");
            if (ms > 30.0)
                CQ_CORE_INFO("[DxGL] linking program {0} took {1:.0f} ms (translation {2:.0f} ms = source patching, SPIR-V and reflection {3:.0f} + SPIRV-Cross {4:.0f} + HLSL compiler or its cache {5:.0f}; Direct3D objects {6:.0f} ms; links so far: {7:.0f} ms)",
                             p.Label.empty() ? std::to_string(c.NextProgramId) : p.Label, ms,
                             std::chrono::duration<double, std::milli>(translatedAt - linkStart).count(), tp.ReflectMs, tp.CrossMs, tp.CompileMs,
                             ms - std::chrono::duration<double, std::milli>(translatedAt - linkStart).count(), s_TotalMs);
        }
        // The pixel shader's statistics from the HLSL compiler's reflection (GLEmu::GetPixelShaderStats; "gpu expect_dx_shader")
        if (!p.IsCompute && !p.Label.empty() && !tp.PS.empty())
        {
            ID3D11ShaderReflection* reflection = nullptr;
            if (SUCCEEDED(D3DReflect(tp.PS.data(), tp.PS.size(), IID_ID3D11ShaderReflection, (void**)&reflection)) && reflection)
            {
                D3D11_SHADER_DESC desc{};
                if (SUCCEEDED(reflection->GetDesc(&desc)))
                    GLEmu::NotePixelShaderStats(p.Label, { (int)desc.TempRegisterCount, (int)desc.DynamicFlowControlCount, (int)desc.InstructionCount, (int)desc.TempArrayCount });
                reflection->Release();
            }
        }
        p.Id = c.NextProgramId++;
        p.Linked = (p.IsCompute ? p.CS != nullptr : (p.VS && p.PS)) && (p.GlobalsRegister < 0 || p.GlobalsBuffer);
        if (!p.Linked)
            p.Log = "Direct3D 11 shader object creation failed";
        else if (!p.Label.empty())
            ProgramLabelGL(p);   // new objects get the name on relinking too
        return p.Linked;
    }

    // 323: debug name (WKPDID_D3DDebugObjectName: shown in PIX, RenderDoc and the D3D11 debug layer's messages)
    void ProgramLabelGL(Program& p)
    {
        static const GUID kDebugObjectName = { 0x429b8c22, 0x9188, 0x4b0c, { 0x87, 0x42, 0xac, 0xb0, 0xbf, 0x85, 0xc2, 0x00 } };
        const UINT size = (UINT)p.Label.size();
        auto name = [&](ID3D11DeviceChild* o) {
            if (o)
                o->SetPrivateData(kDebugObjectName, size, size ? p.Label.data() : nullptr);
        };
        name(p.VS);
        name(p.PS);
        name(p.CS);
        name(p.GlobalsBuffer);
    }

    UniformSlot* FindUniform(Program& p, GLint location)
    {
        if (location < 0 || location >= (GLint)p.Uniforms.size())
            return nullptr;
        return &p.Uniforms[(size_t)location];
    }
}

#endif
