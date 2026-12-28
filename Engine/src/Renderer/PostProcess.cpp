#include "Renderer/SceneDepth.h"
#include "Renderer/TemporalKernel.h"
#include "Core/Time/TimeManager.h"
#include "Core/Math/Math.h"
#include "Renderer/ContentChanges.h"
#include "Renderer/LostFrames.h"
#include "Renderer/PassSplit.h"
#include <string_view>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <chrono>
#include "Core/Serialization/SceneSerializer.h"
#include "PostProcess.h"
#include "ExactDepth.h"
#include "ShadowBoxes.h"
#include "Core/Profiling/FrameProfiler.h"
#include "Core/Tiering/QualitySettings.h"
#include "Core/Logging/Log.h"
#include "RHI/RenderCommand.h"
#include "RHI/Texture.h"
#include "Renderer/Renderer.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"
#include "Renderer/AntiAliasing.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Renderer/RayTracing/RayTracedEffects.h"
#include "Core/Console/ConsoleVariables.h"
#include "Renderer/FSR2/FSR2Upscaler.h"
#include "Renderer/FSR2/FSR2GL.h"
#include "Renderer/Upscalers/DLSSUpscaler.h"
#include "Renderer/Upscalers/XeSSUpscaler.h"
#include "Renderer/Upscalers/MetalFXUpscaler.h"
#include "Scene/Scene.h"
#include "Core/Automation/Automation.h"

#include <glad/glad.h>
#include <glm/gtc/packing.hpp>
#include <glm/gtc/type_ptr.hpp>
// The SMAA area / search textures (Jimenez et al., MIT): iryoku/smaa Textures/*.h
#include "../../../External/smaa/Textures/AreaTex.h"
#include "../../../External/smaa/Textures/SearchTex.h"
#if defined(_MSC_VER)
    #pragma warning(push, 0)   // (its structure is padded on purpose)
#endif
#include "../../../External/NVIDIAImageScaling/NIS/NIS_Config.h"
#if defined(_MSC_VER)
    #pragma warning(pop)
#endif
#include "Renderer/TextureSlots.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <map>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace Conqueror
{
    namespace
    {
        // The temporal upscalers resolved on the tone-mapped LDR frame (RunFinal): they replace the TAA resolve and keep their
        // own histories
        bool IsLDRTemporalUpscaler(UpscalerMode mode) { return mode == UpscalerMode::TAAU || mode == UpscalerMode::SGSR2; }

        std::unordered_map<std::string, std::shared_ptr<Shader>> s_Shaders;
        std::shared_ptr<VertexArray> s_QuadVA;
        uint32_t s_EmptyVAO = 0;   // no vertex buffers (DrawWithoutBuffers)

        // The standing camera's sample weights (TemporalKernel.h) for the phase counts and scales (steps of half a percent) in use: one for each quality mode of the open views
        struct KernelTexture
        {
            uint32_t Texture = 0;
            int Cells = 0;
        };
        std::map<std::pair<uint32_t, int>, KernelTexture> s_TemporalKernels;
        std::shared_ptr<VertexBuffer> s_QuadVB;
        std::shared_ptr<IndexBuffer> s_QuadIB;
        PostProcessStack* s_Default = nullptr;

        void LoadShader(const char* name, const char* path)
        {
            s_Shaders[name] = Shader::Create(path);
        }

        bool Valid(const std::shared_ptr<Shader>& s) { return s && s->IsValid(); }

        // The stack whose scene is being drawn right now (for the Temporal AA jitter)
        PostProcessStack* s_Current = nullptr;

        // The SMAA T2x jitter and the SMAA subsample indices. SMAA.hlsl: jitters { (0.25, -0.25), (-0.25, 0.25) } with
        // subsampleIndices { (1, 1, 1, 0), (2, 2, 2, 0) } in D3D texture space (y down); since y is up in OpenGL texture space
        // the y component of the jitter is flipped: (0.25, 0.25) -> S0, (-0.25, -0.25) -> S1
        glm::vec2 SMAAT2xJitter(uint32_t frame)
        {
            return (frame & 1u) ? glm::vec2(-0.25f, -0.25f) : glm::vec2(0.25f, 0.25f);
        }

        glm::vec4 SMAAT2xSubsampleIndices(uint32_t frame)
        {
            return (frame & 1u) ? glm::vec4(2.0f, 2.0f, 2.0f, 0.0f) : glm::vec4(1.0f, 1.0f, 1.0f, 0.0f);
        }

        float Halton(uint32_t index, uint32_t base)
        {
            float f = 1.0f, r = 0.0f;
            while (index > 0)
            {
                f /= (float)base;
                r += f * (float)(index % base);
                index /= base;
            }
            return r;
        }

        // TAA's and TAAU's jitter in pixels of the drawn image: -0.5 .. 0.5
        glm::vec2 HaltonJitter(uint32_t phase)
        {
            return { Halton(phase + 1u, 2) - 0.5f, Halton(phase + 1u, 3) - 0.5f };
        }

        const KernelTexture& TemporalKernelTexture(uint32_t phases, float scale)
        {
            const int step = (int)std::lround(scale * 200.0f);
            if (const auto it = s_TemporalKernels.find({ phases, step }); it != s_TemporalKernels.end())
                return it->second;
            if (s_TemporalKernels.size() >= 8)   // (the resolution's slider passes through many)
            {
                for (auto& [key, old] : s_TemporalKernels)
                    glDeleteTextures(1, &old.Texture);
                s_TemporalKernels.clear();
            }
            KernelTexture& kernel = s_TemporalKernels[{ phases, step }];
            std::vector<glm::vec2> jitter;
            for (uint32_t i = 0; i < phases; ++i)
                jitter.push_back(HaltonJitter(i));
            const TemporalKernel weights = TemporalKernel::Build(jitter, (float)step / 200.0f);
            kernel.Cells = weights.Cells;
            const GLsizei width = 3 * weights.Cells, height = weights.Cells * weights.Phases;
            glCreateTextures(GL_TEXTURE_2D, 1, &kernel.Texture);
            glTextureStorage2D(kernel.Texture, 1, GL_RGBA16F, width, height);
            glTextureSubImage2D(kernel.Texture, 0, 0, 0, width, height, GL_RGBA, GL_FLOAT, weights.Texels.data());
            glTextureParameteri(kernel.Texture, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(kernel.Texture, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(kernel.Texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(kernel.Texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            return kernel;
        }

        void BindTexture(uint32_t unit, uint32_t texture)
        {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, texture);
        }

        // A program keeps every sampler it declares active, also those the chosen mode does not read, and a sampler keeps its unit
        // between passes (TransientLight's u_Depth stays on unit 5 after mode 5). A unit the pass does not bind still holds an earlier
        // pass's texture, which can be the target this pass draws into: a feedback loop, undefined in GL (CQ_GL_FEEDBACK=1 reported
        // TransientLight mode 7 sampling its own output through u_Depth). The units a pass's samplers point at but the pass does not bind
        // are cleared first
        void ClearTextureUnits(std::initializer_list<uint32_t> units)
        {
            for (uint32_t unit : units)
                BindTexture(unit, 0);
        }

        // A Kelvin-like temperature / tint -> white balance multiplier (Unity's simple approach)
        glm::vec3 WhiteBalance(float temperature, float tint)
        {
            float t = temperature * 0.6f;
            float g = tint * 0.6f;
            glm::vec3 warm(1.0f + t * 0.35f, 1.0f + t * 0.05f - g * 0.25f, 1.0f - t * 0.45f);
            warm.g *= 1.0f - g * 0.2f;
            warm.r *= 1.0f + g * 0.1f;
            warm.b *= 1.0f + g * 0.1f;
            // keep the brightness
            float lum = 0.2126f * warm.r + 0.7152f * warm.g + 0.0722f * warm.b;
            return glm::max(warm / std::max(lum, 0.01f), glm::vec3(0.0f));
        }
    }

    // ================================================================== PostProcess (shared)

    void PostProcess::Init()
    {
        float quadVertices[] = {
            -1.0f,  1.0f,  0.0f, 1.0f,
            -1.0f, -1.0f,  0.0f, 0.0f,
             1.0f, -1.0f,  1.0f, 0.0f,
             1.0f,  1.0f,  1.0f, 1.0f
        };
        uint32_t quadIndices[] = { 0, 1, 2, 2, 3, 0 };
        s_QuadVA = VertexArray::Create();
        s_QuadVB = VertexBuffer::Create(quadVertices, sizeof(quadVertices));
        s_QuadVB->SetLayout({ { ShaderDataType::Float2, "a_Position" }, { ShaderDataType::Float2, "a_TexCoord" } });
        s_QuadVA->AddVertexBuffer(s_QuadVB);
        s_QuadIB = IndexBuffer::Create(quadIndices, 6);
        s_QuadVA->SetIndexBuffer(s_QuadIB);

        LoadShader("FXAA", "Engine/src/Shaders/PostProcess/FXAA.cqsh");
        LoadShader("SMAAEdge", "Engine/src/Shaders/PostProcess/SMAA_Edge.cqsh");
        LoadShader("SMAAWeights", "Engine/src/Shaders/PostProcess/SMAA_Weights.cqsh");
        LoadShader("SMAABlend", "Engine/src/Shaders/PostProcess/SMAA_Blend.cqsh");
        LoadShader("SMAAT2xResolve", "Engine/src/Shaders/PostProcess/SMAA_T2xResolve.cqsh");
        LoadShader("TAAU", "Engine/src/Shaders/PostProcess/TAAU.cqsh");
        // OWN-1: TAAU in a frame without events, the camera still / moving (Include/TAAUFragment.glsl)
        LoadShader("TAAUStill", "Engine/src/Shaders/PostProcess/TAAUStill.cqsh");
        LoadShader("RawFrame", "Engine/src/Shaders/PostProcess/RawFrame.cqsh");
        LoadShader("TAAUStillPlain", "Engine/src/Shaders/PostProcess/TAAUStillPlain.cqsh");
        LoadShader("TAAUStillRegions", "Engine/src/Shaders/PostProcess/TAAUStillRegions.cqsh");
        LoadShader("TAAUMove", "Engine/src/Shaders/PostProcess/TAAUMove.cqsh");
        LoadShader("TAAUPlain", "Engine/src/Shaders/PostProcess/TAAUPlain.cqsh");
        LoadShader("TAAUReactive", "Engine/src/Shaders/PostProcess/TAAUReactive.cqsh");
        LoadShader("TAAUStillReactive", "Engine/src/Shaders/PostProcess/TAAUStillReactive.cqsh");
        LoadShader("TAAUPlainRegions", "Engine/src/Shaders/PostProcess/TAAUPlainRegions.cqsh");
        LoadShader("MovingShadowMask", "Engine/src/Shaders/PostProcess/MovingShadowMask.cqsh");
        LoadShader("SGSR2_Convert", "Engine/src/Shaders/PostProcess/SGSR2_Convert.cqsh");
        LoadShader("SGSR2_Upscale", "Engine/src/Shaders/PostProcess/SGSR2_Upscale.cqsh");
        LoadShader("MotionVectors", "Engine/src/Shaders/PostProcess/MotionVectors.cqsh");
        LoadShader("GBAAResolve", "Engine/src/Shaders/PostProcess/GBAA_Resolve.cqsh");
        LoadShader("SRAAResolve", "Engine/src/Shaders/PostProcess/SRAA_Resolve.cqsh");
        LoadShader("MLAAEdge", "Engine/src/Shaders/PostProcess/MLAA_Edge.cqsh");
        LoadShader("MLAAWeights", "Engine/src/Shaders/PostProcess/MLAA_Weights.cqsh");
        LoadShader("DEAA", "Engine/src/Shaders/PostProcess/DEAA.cqsh");
        LoadShader("MSAAResolve", "Engine/src/Shaders/PostProcess/MSAAResolve.cqsh");
        LoadShader("Downsample", "Engine/src/Shaders/PostProcess/Downsample.cqsh");
        LoadShader("DepthCopy", "Engine/src/Shaders/PostProcess/DepthCopy.cqsh");
        LoadShader("FSR_EASU", "Engine/src/Shaders/PostProcess/FSR_EASU.cqsh");
        LoadShader("SpatialUpscale", "Engine/src/Shaders/PostProcess/SpatialUpscale.cqsh");
        LoadShader("FSR_RCAS", "Engine/src/Shaders/PostProcess/FSR_RCAS.cqsh");
        LoadShader("CAS", "Engine/src/Shaders/PostProcess/CAS.cqsh");
        LoadShader("CAS_Scale", "Engine/src/Shaders/PostProcess/CAS_Scale.cqsh");
        LoadShader("NIS", "Engine/src/Shaders/PostProcess/NIS.cqsh");
        LoadShader("NIS_Sharpen", "Engine/src/Shaders/PostProcess/NIS_Sharpen.cqsh");
        LoadShader("CMAA2Edges", "Engine/src/Shaders/PostProcess/CMAA2_Edges.cqsh");
        LoadShader("CMAA2Args", "Engine/src/Shaders/PostProcess/CMAA2_Args.cqsh");
        LoadShader("CMAA2Process", "Engine/src/Shaders/PostProcess/CMAA2_Process.cqsh");
        LoadShader("CMAA2Apply", "Engine/src/Shaders/PostProcess/CMAA2_Apply.cqsh");
        LoadShader("HaloFlare", "Engine/src/Shaders/PostProcess/HaloFlare.cqsh");
        LoadShader("Bloom", "Engine/src/Shaders/PostProcess/Bloom.cqsh");
        LoadShader("SSAO", "Engine/src/Shaders/PostProcess/SSAO.cqsh");
        LoadShader("SSAOSingle", "Engine/src/Shaders/PostProcess/SSAOSingle.cqsh");
        LoadShader("SSAOBlur", "Engine/src/Shaders/PostProcess/SSAOBlur.cqsh");
        LoadShader("SSAOBlurFull", "Engine/src/Shaders/PostProcess/SSAOBlurFull.cqsh");
        LoadShader("Composite", "Engine/src/Shaders/PostProcess/Composite.cqsh");
        LoadShader("Sharpen", "Engine/src/Shaders/PostProcess/Sharpen.cqsh");
        LoadShader("SharpenPlain", "Engine/src/Shaders/PostProcess/SharpenPlain.cqsh");
        LoadShader("EdgeMask", "Engine/src/Shaders/PostProcess/EdgeMask.cqsh");
        LoadShader("EdgePairs", "Engine/src/Shaders/PostProcess/EdgePairs.cqsh");
        LoadShader("SSR", "Engine/src/Shaders/PostProcess/SSR.cqsh");
        LoadShader("SSRComposite", "Engine/src/Shaders/PostProcess/SSRComposite.cqsh");
        LoadShader("VolumetricFog", "Engine/src/Shaders/PostProcess/VolumetricFog.cqsh");
        LoadShader("Clouds", "Engine/src/Shaders/PostProcess/Clouds.cqsh");
        LoadShader("CloudsResolve", "Engine/src/Shaders/PostProcess/CloudsResolve.cqsh");
        LoadShader("CloudDome", "Engine/src/Shaders/PostProcess/CloudDome.cqsh");
        LoadShader("CloudNoise", "Engine/src/Shaders/PostProcess/CloudNoise.cqsh");
        LoadShader("SceneFX", "Engine/src/Shaders/PostProcess/SceneFX.cqsh");
        LoadShader("SceneFXCopy", "Engine/src/Shaders/PostProcess/SceneFXCopy.cqsh");
        LoadShader("TAA", "Engine/src/Shaders/PostProcess/TAA.cqsh");
        // OWN-1: TAA in a frame without events, the camera still / moving (Include/TAAFragment.glsl)
        LoadShader("TAAStill", "Engine/src/Shaders/PostProcess/TAAStill.cqsh");
        LoadShader("TAAMove", "Engine/src/Shaders/PostProcess/TAAMove.cqsh");
        // The regions of a still frame no moving object reaches, and the pass that finds them
        LoadShader("TAAStillPlain", "Engine/src/Shaders/PostProcess/TAAStillPlain.cqsh");
        LoadShader("TAARegions", "Engine/src/Shaders/PostProcess/TAARegions.cqsh");
        // Liste 1 item 14: the same while the camera moves
        LoadShader("TAAMovePlain", "Engine/src/Shaders/PostProcess/TAAMovePlain.cqsh");
        LoadShader("TAAMoveNear", "Engine/src/Shaders/PostProcess/TAAMoveNear.cqsh");
        LoadShader("TAAMoveRegions", "Engine/src/Shaders/PostProcess/TAAMoveRegions.cqsh");
        LoadShader("TAAPicture", "Engine/src/Shaders/PostProcess/TAAPicture.cqsh");
        LoadShader("TAAMoveCells", "Engine/src/Shaders/PostProcess/TAAMoveCells.cqsh");
        // The same frames when a light's power changed in them (a muzzle flash)
        LoadShader("TAAStillLight", "Engine/src/Shaders/PostProcess/TAAStillLight.cqsh");
        LoadShader("TAAStillPlainLight", "Engine/src/Shaders/PostProcess/TAAStillPlainLight.cqsh");
        LoadShader("TAAMoveLight", "Engine/src/Shaders/PostProcess/TAAMoveLight.cqsh");
        LoadShader("TAAStillReactive", "Engine/src/Shaders/PostProcess/TAAStillReactive.cqsh");
        LoadShader("TAAMoveReactive", "Engine/src/Shaders/PostProcess/TAAMoveReactive.cqsh");
        LoadShader("TAAMovePlainReactive", "Engine/src/Shaders/PostProcess/TAAMovePlainReactive.cqsh");
        LoadShader("TAAMoveReactiveCheck", "Engine/src/Shaders/PostProcess/TAAMoveReactiveCheck.cqsh");
        LoadShader("TAAStillReactiveLight", "Engine/src/Shaders/PostProcess/TAAStillReactiveLight.cqsh");
        LoadShader("TAAMoveReactiveLight", "Engine/src/Shaders/PostProcess/TAAMoveReactiveLight.cqsh");
        LoadShader("TAAMovePlainLight", "Engine/src/Shaders/PostProcess/TAAMovePlainLight.cqsh");
        LoadShader("Stabilize", "Engine/src/Shaders/PostProcess/Stabilize.cqsh");
        LoadShader("RejectMix", "Engine/src/Shaders/PostProcess/RejectMix.cqsh");
        LoadShader("BackgroundHistory", "Engine/src/Shaders/PostProcess/BackgroundHistory.cqsh");
        LoadShader("FSR2Reactive", "Engine/src/Shaders/PostProcess/FSR2Reactive.cqsh");
        LoadShader("FSR2Hold", "Engine/src/Shaders/PostProcess/FSR2Hold.cqsh");
        LoadShader("FSR2FreezeMask", "Engine/src/Shaders/PostProcess/FSR2FreezeMask.cqsh");
        LoadShader("TransientLight", "Engine/src/Shaders/PostProcess/TransientLight.cqsh");
        LoadShader("SunLit", "Engine/src/Shaders/PostProcess/SunLit.cqsh");
        LoadShader("SunNow", "Engine/src/Shaders/PostProcess/SunNow.cqsh");
        LoadShader("ExactHist", "Engine/src/Shaders/PostProcess/ExactHist.cqsh");
        LoadShader("ExactHistMoves", "Engine/src/Shaders/PostProcess/ExactHistMoves.cqsh");
        LoadShader("ExactFill", "Engine/src/Shaders/PostProcess/ExactFill.cqsh");
        LoadShader("MotionTiles", "Engine/src/Shaders/PostProcess/MotionTiles.cqsh");
        LoadShader("MotionTilesMask", "Engine/src/Shaders/PostProcess/MotionTilesMask.cqsh");
        LoadShader("DepthOfField", "Engine/src/Shaders/PostProcess/DepthOfField.cqsh");
        LoadShader("MotionBlur", "Engine/src/Shaders/PostProcess/MotionBlur.cqsh");
        LoadShader("AutoExposure", "Engine/src/Shaders/PostProcess/AutoExposure.cqsh");
        LoadShader("SSGI", "Engine/src/Shaders/PostProcess/SSGI.cqsh");
        LoadShader("DepthTiles", "Engine/src/Shaders/PostProcess/DepthTiles.cqsh");
        LoadShader("GeometryRegions", "Engine/src/Shaders/PostProcess/GeometryRegions.cqsh");
        LoadShader("SSGIFilter", "Engine/src/Shaders/PostProcess/SSGIFilter.cqsh");

        s_Default = new PostProcessStack();
    }

    void PostProcess::Shutdown()
    {
        delete s_Default;
        s_Default = nullptr;
        s_Shaders.clear();
        s_QuadVA.reset();
        if (s_EmptyVAO)
            glDeleteVertexArrays(1, &s_EmptyVAO);
        s_EmptyVAO = 0;
        for (auto& [key, kernel] : s_TemporalKernels)
            glDeleteTextures(1, &kernel.Texture);
        s_TemporalKernels.clear();
        s_QuadVB.reset();
        s_QuadIB.reset();
    }

    PostProcessStack& PostProcess::Default()
    {
        if (!s_Default)
            s_Default = new PostProcessStack();
        return *s_Default;
    }

    void PostProcess::BeginScene(uint32_t width, uint32_t height) { Default().BeginScene(width, height); }
    void PostProcess::EndScene() { Default().EndScene(); }
    void PostProcess::ApplyFXAA() { Default().ApplyFXAA(); }
    void PostProcess::ApplySMAA() { Default().ApplySMAA(); }
    void PostProcess::ApplyHaloFlare(const glm::vec2& lightScreenPos, const glm::vec3& lightColor,
                                     bool lightVisible, bool haloEnabled, std::shared_ptr<Texture2D> haloTexture,
                                     float haloStrength, bool flareEnabled, float flareStrength,
                                     const std::vector<Scene::FlareElement>& flareElements)
    {
        Default().ApplyHaloFlare(lightScreenPos, lightColor, lightVisible, haloEnabled, haloTexture, haloStrength, flareEnabled, flareStrength, flareElements);
    }

    void PostProcess::DrawFullscreenQuad()
    {
        if (!s_QuadVA)
            return;
        s_QuadVA->Bind();
        RenderCommand::DrawIndexed(s_QuadVA, 6);
    }

    // Two frames' focal lengths, now / before (a view transform is rigid: the focal length is the length of the view-projection's y row / that of its w row)
    static float FocalScale(const glm::mat4& before, const glm::mat4& now)
    {
        const auto focalOf = [](const glm::mat4& m)
        {
            const float w = glm::length(glm::vec3(m[0][3], m[1][3], m[2][3]));
            return w > 1e-8f ? glm::length(glm::vec3(m[0][1], m[1][1], m[2][1])) / w : 0.0f;
        };
        const float a = focalOf(before), b = focalOf(now);
        return a > 1e-6f && b > 1e-6f ? b / a : 1.0f;
    }

    void PostProcess::DrawWithoutBuffers(uint32_t vertices)
    {
        if (!s_EmptyVAO)
            glCreateVertexArrays(1, &s_EmptyVAO);
        glBindVertexArray(s_EmptyVAO);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)vertices);
        glBindVertexArray(0);
        Renderer::GetStats().DrawCalls++;
    }

    std::shared_ptr<Shader> PostProcess::GetShader(const char* name)
    {
        auto it = s_Shaders.find(name);
        const std::string_view wanted(name);
        // (only r.TAAMoveRegions 2 and r.TAARegions 2 ask for these: twice the size of the others)
        if (it == s_Shaders.end() && (wanted == "TAAMoveCheck" || wanted == "TAAMoveCheckLight" || wanted == "TAAStillCheck"))
        {
            LoadShader(name, wanted == "TAAMoveCheck" ? "Engine/src/Shaders/PostProcess/TAAMoveCheck.cqsh" : wanted == "TAAStillCheck" ? "Engine/src/Shaders/PostProcess/TAAStillCheck.cqsh" : "Engine/src/Shaders/PostProcess/TAAMoveCheckLight.cqsh");
            it = s_Shaders.find(name);
        }
        if (it == s_Shaders.end() && wanted == "DisplayCopy")   // Post.HDR off
        {
            LoadShader(name, "Engine/src/Shaders/PostProcess/DisplayCopy.cqsh");
            it = s_Shaders.find(name);
        }
        return it != s_Shaders.end() ? it->second : nullptr;
    }

    // ================================================================== PostProcessStack

    PostProcessStack::PostProcessStack() = default;

    PostProcessStack::~PostProcessStack()
    {
        m_PoolDisabled = true;
        TrimTargetPools(true);
        DestroyTarget(m_AO);
        DestroyTarget(m_AOFull);
        DestroyTarget(m_AfterPass[0]);
        DestroyTarget(m_AfterPass[1]);
        DestroyTarget(m_AOBlur);
        DestroyTarget(m_AOPrev);
        m_AOHasFrame = false;
        m_AOPrevValid = false;
        for (auto& rt : m_BloomMips) DestroyTarget(rt);
        for (auto& rt : m_BloomUp) DestroyTarget(rt);
        DestroyTarget(m_LDR);
        DestroyTarget(m_SMAAEdges);
        DestroyTarget(m_SMAAWeights);
        DestroyTarget(m_Temp);
        DestroyTarget(m_Temp2);
        DestroyTarget(m_Upscale);
        DestroyTarget(m_T2xHistory[0]);
        DestroyTarget(m_T2xHistory[1]);
        DestroyTarget(m_TAAUHistory[0]);
        DestroyTarget(m_TAAUHistory[1]);
        DestroyTarget(m_TAAURejectAA);
        DestroyTarget(m_TAAUDisplay);
        DestroyTarget(m_SGSR2Motion);
        DestroyTarget(m_SGSR2History[0]);
        DestroyTarget(m_SGSR2History[1]);
        if (m_PrevDepth)
        {
            glDeleteTextures(1, &m_PrevDepth);
            m_PrevDepth = 0;
        }
        if (m_BackgroundFramebuffer)
        {
            glDeleteFramebuffers(1, &m_BackgroundFramebuffer);
            m_BackgroundFramebuffer = 0;
        }
        m_PrevDepthValid = false;
        DestroyTarget(m_MotionVectors);
        DestroyTarget(m_FSR2Output);
        DestroyTarget(m_FSR2Hold);
        DestroyTarget(m_SpatialHold);
        DestroyTarget(m_FSR2HoldState[0]);
        DestroyTarget(m_FSR2HoldState[1]);
        DestroyTarget(m_FSR2FreezeMask);
        DestroyTarget(m_TransientHDR);
        DestroyTarget(m_TAAUExactFar);
        DestroyTarget(m_TAAUFarHist[0]);
        DestroyTarget(m_TAAUFarHist[1]);
        DestroyTarget(m_TAAUExactHist);
        DestroyTarget(m_RawTarget);
        DestroyTarget(m_RawVelocity);
        for (RawFrame& frame : m_RawFrames)
            frame = RawFrame{};
        DestroyTarget(m_TAAUMask);
        DestroyTarget(m_TAAUShadowHist[0]);
        DestroyTarget(m_TAAUShadowHist[1]);
        m_TAAUShadowHistValid = false;
        for (RenderTarget* rt : { &m_TAAUSunRegions, &m_TAAUSunLit, &m_TAAUSunTone, &m_TAAUSunNow[0], &m_TAAUSunNow[1], &m_TAAUSunState[0], &m_TAAUSunState[1] })
            DestroyTarget(*rt);
        m_TAAUSunValid = false;
        DestroyTarget(m_LDRUnlit);
        DestroyTarget(m_FSR2Display);
        DestroyTarget(m_TAAUTransientDisplay);
        DestroyTarget(m_TAAUTransientInput);
        m_FSR2LightChangeFrames = 0;
        for (uint32_t& fb : m_FSR2HoldFramebuffer)
        {
            if (fb)
                glDeleteFramebuffers(1, &fb);
            fb = 0;
        }
        m_FSR2HoldValid = false;
        m_FSR2.reset();
        DestroyTarget(m_DLSSOutput);
        m_DLSS.reset();
        DestroyTarget(m_XeSSOutput);
        m_XeSS.reset();
        DestroyTarget(m_MetalFXOutput);
        m_MetalFX.reset();
        DestroyTarget(m_GBAAEdges);
        if (m_GeometryFramebuffer) glDeleteFramebuffers(1, &m_GeometryFramebuffer);
        DestroySRAATargets();
        DestroyCoverageFramebuffer();
        DestroyTileFramebuffer();
        if (m_SMAAAreaTex) glDeleteTextures(1, &m_SMAAAreaTex);
        if (m_SMAASearchTex) glDeleteTextures(1, &m_SMAASearchTex);
        if (m_NISCoefScaler) glDeleteTextures(1, &m_NISCoefScaler);
        if (m_NISCoefUSM) glDeleteTextures(1, &m_NISCoefUSM);
        if (m_NISConstants) glDeleteBuffers(1, &m_NISConstants);
        DestroyCMAA2Resources();
        ReleaseEffectTargets();
        if (s_Current == this)
            s_Current = nullptr;
    }

    namespace
    {
        uint32_t TargetBytesPerPixel(uint32_t format)
        {
            switch (format)
            {
                case GL_R8: return 1;
                case GL_RG8: case GL_R16F: return 2;
                case GL_RGBA8: case GL_RG16F: case GL_R32F: case GL_R11F_G11F_B10F: case GL_RGB10_A2: case GL_R32UI: return 4;
                case GL_RGBA16F: case GL_RG32F: case GL_RGBA16: return 8;
                case GL_RGBA32F: return 16;
                default: return 8;
            }
        }
    }

    void PostProcessStack::TrimTargetPools(bool all)
    {
        // The pool limit: effect targets unused for more than a minute or whose total exceeds 384 MB are deleted (starting from the
        // oldest); at most 3 scene target sets and 2 coverage buffers are kept waiting
        constexpr uint32_t kMaxAge = 3600;
        constexpr uint64_t kMaxBytes = 384ull << 20;
        uint64_t bytes = 0;
        for (const auto& p : m_TargetPool)
            bytes += p.Bytes;
        for (size_t i = 0; i < m_TargetPool.size();)
        {
            if (all || m_PoolClock - m_TargetPool[i].Clock > kMaxAge || bytes > kMaxBytes)
            {
                RenderTarget& rt = m_TargetPool[i].Rt;
                bytes -= m_TargetPool[i].Bytes;
                if (rt.Framebuffer) glDeleteFramebuffers(1, &rt.Framebuffer);
                if (rt.Texture) glDeleteTextures(1, &rt.Texture);
                m_TargetPool.erase(m_TargetPool.begin() + (std::ptrdiff_t)i);
            }
            else
                ++i;
        }
        for (size_t i = 0; i < m_ScenePool.size();)
        {
            if (all || m_PoolClock - m_ScenePool[i].Clock > kMaxAge || m_ScenePool.size() > 3)
                m_ScenePool.erase(m_ScenePool.begin() + (std::ptrdiff_t)i);
            else
                ++i;
        }
        for (size_t i = 0; i < m_CoveragePool.size();)
        {
            if (all || m_PoolClock - m_CoveragePool[i].Clock > kMaxAge || m_CoveragePool.size() > 2)
            {
                auto& c = m_CoveragePool[i];
                if (!c.Rbs.empty()) glDeleteRenderbuffers((GLsizei)c.Rbs.size(), c.Rbs.data());
                if (c.Fbo) glDeleteFramebuffers(1, &c.Fbo);
                m_CoveragePool.erase(m_CoveragePool.begin() + (std::ptrdiff_t)i);
            }
            else
                ++i;
        }
    }

    void PostProcessStack::CreateTarget(RenderTarget& rt, uint32_t width, uint32_t height, uint32_t internalFormat)
    {
        DestroyTarget(rt);
        rt.Width = std::max(width, 1u);
        rt.Height = std::max(height, 1u);
        bool reused = false;
        for (size_t i = 0; i < m_TargetPool.size(); ++i)
        {
            const auto& p = m_TargetPool[i];
            if (p.Rt.Width == rt.Width && p.Rt.Height == rt.Height && p.Format == internalFormat)
            {
                rt.Texture = p.Rt.Texture;
                rt.Framebuffer = p.Rt.Framebuffer;
                m_TargetPool.erase(m_TargetPool.begin() + (std::ptrdiff_t)i);
                reused = true;
                m_OpaqueSyncFrames = 1;   // Liste 1 item 8: a set back from the pool races too
                break;
            }
        }
        if (reused)
            glBindFramebuffer(GL_FRAMEBUFFER, rt.Framebuffer);
        else
        {
            m_SyncAfterRebuild = 3; m_OpaqueSyncFrames = 1;   // a new allocation: the driver race at first use (f016b689)
            glGenTextures(1, &rt.Texture);
            glBindTexture(GL_TEXTURE_2D, rt.Texture);
            glTexStorage2D(GL_TEXTURE_2D, 1, internalFormat, (GLsizei)rt.Width, (GLsizei)rt.Height);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &rt.Framebuffer);
            glBindFramebuffer(GL_FRAMEBUFFER, rt.Framebuffer);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt.Texture, 0);
        }
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            CQ_CORE_ERROR("PostProcess: incomplete render target {0}x{1}", rt.Width, rt.Height);
        else
        {
            // A new texture starts with the contents left in GPU memory (pieces of old frames, of other textures; 32x32 blocks on AMD): it
            // is cleared as soon as it is created. A target read without being cleared (the TAA history / state, the reactive mask, the
            // motion vectors) could rarely show another image in blocks on top of the cubes in the game (a checkerboard, a transparent
            // look). The distance of a zero history is 0: TAA matches it with no surface. The whole is written regardless of the scissor
            // and colour mask at that moment
            const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
            GLboolean mask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
            glGetBooleanv(GL_COLOR_WRITEMASK, mask);
            glDisable(GL_SCISSOR_TEST);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            glClearBufferfv(GL_COLOR, 0, zero);
            glColorMask(mask[0], mask[1], mask[2], mask[3]);
            if (scissor)
                glEnable(GL_SCISSOR_TEST);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void PostProcessStack::DestroyTarget(RenderTarget& rt)
    {
        if (!m_PoolDisabled && rt.Texture && rt.Framebuffer)
        {
            GLint fmt = 0;
            glGetTextureLevelParameteriv(rt.Texture, 0, GL_TEXTURE_INTERNAL_FORMAT, &fmt);
            const uint64_t bytes = (uint64_t)rt.Width * rt.Height * TargetBytesPerPixel((uint32_t)fmt);
            m_TargetPool.push_back({ rt, (uint32_t)fmt, bytes, m_PoolClock });
            rt = RenderTarget{};
            return;
        }
        if (rt.Framebuffer) glDeleteFramebuffers(1, &rt.Framebuffer);
        if (rt.Texture) glDeleteTextures(1, &rt.Texture);
        rt = RenderTarget{};
    }

    void PostProcessStack::EnsureTargets(uint32_t width, uint32_t height)
    {
        CQ_PROFILE_SAMPLE("Render.EnsureTargets", Rendering);
        uint32_t samples = m_WantSamples > 0 ? m_WantSamples : 1;
        // Temporal AA does its own anti-aliasing: an unnecessary cost together with MSAA (except TXAA: MSAA + a temporal
        // filter)
        if (m_WantTAA && !m_WantTXAA && !m_WantMultisampleTAA)
            samples = 1;
        // EQAA / CSAA: the scene is drawn into a separate framebuffer (a renderbuffer with coverage samples); the scene
        // target is the resolved single sample
        if (m_WantCoverageSamples > 0)
            samples = 1;
        samples = std::min<uint32_t>(samples, (uint32_t)std::max(1, AntiAliasing::GetRealCaps().MaxSamples));
        const bool direct = m_WantDirect;
        const uint32_t tileSamples = direct && samples > 1 && !m_KeepSceneDepth && !m_TileFailed && GLProfile::Current().TileResolve ? samples : 1u;
        if (tileSamples > 1)
            samples = 1;
        // The albedo attachment needs the normal attachment (the attachment order is fixed: 1 normal, 2 albedo). Temporal AA also reads
        // the motion flag in the normal attachment's w (so a moving object leaves no trail)
        // 290: with AO on, the indirect lighting attachment (4); since the attachment order is fixed, 1-3 are created too. On a system
        // that cannot draw 5 colour attachments (the lower limit of ES 3.0 / WebGL 2 is 4) AO is applied to the whole colour as before
        static GLint s_MaxDrawBuffers = 0;
        if (s_MaxDrawBuffers == 0)
        {
            GLint attachments = 0;
            glGetIntegerv(GL_MAX_DRAW_BUFFERS, &s_MaxDrawBuffers);
            glGetIntegerv(GL_MAX_COLOR_ATTACHMENTS, &attachments);
            s_MaxDrawBuffers = std::max<GLint>(std::min(s_MaxDrawBuffers, attachments), 1);
        }
        const bool wantIndirect = m_WantIndirect && s_MaxDrawBuffers >= 5;
        const bool wantNormals = m_WantNormals || m_WantAlbedo || m_WantTAA || m_WantGeometry || wantIndirect;
        // TAA: the sun shadow attachment (3) is written too; since the attachment order is fixed, the
        // albedo attachment (2) is created too
        const bool wantShadowMask = m_WantTAA || wantIndirect;
        const bool wantAlbedo = m_WantAlbedo || wantShadowMask;
        const bool coverageOk = m_CoverageSamples == m_WantCoverageSamples;
        if (m_SceneFramebuffer && m_Width == width && m_Height == height && m_Samples == samples && m_HasNormals == wantNormals &&
            m_HasAlbedo == wantAlbedo && m_HasShadowMask == wantShadowMask && m_HasIndirect == wantIndirect && coverageOk && m_Direct == direct && m_TileSamples == tileSamples)
            return;

        PassSplit::Unsettle();
        // The scene targets are being rebuilt (the size, sample count or attachments changed): the temporal histories belong to the old
        // targets and all restart. They used to be reset only when the size changed: when an attachment / sample count changed at the same
        // size, the TAA, SSGI and cloud histories counted as valid and could read old contents not matching the new targets
        // 386: if only the size changed (the same attachments / samples) native TAA's history is carried over: the history holds the same
        // field of view of the screen, and a pixel reprojected with the previous frame's matrix is read by UV from the texture at the old
        // size. The history used to be dropped and the view redrawn 15 times in the same frame (the warm-up): pressing Maximize On Play froze
        // the editor for ~0.2-0.5 s
        const bool sizeOnly = m_SceneFramebuffer && m_Samples == samples && m_HasNormals == wantNormals && m_HasAlbedo == wantAlbedo &&
                              m_HasShadowMask == wantShadowMask && m_HasIndirect == wantIndirect && coverageOk && m_Direct == direct && (m_Width != width || m_Height != height);
        const bool carryTAA = sizeOnly && m_HistoryValid && m_HasPrevViewProj && m_Width > 0 && m_Height > 0 && m_TAARanFrame + 1u == m_FrameIndex;
        const bool carryTAAU = sizeOnly && m_TAAUValid && m_HasPrevViewProj && m_Width > 0 && m_Height > 0 && m_TAAURanFrame + 1u == m_FrameIndex;
        ResetTemporalHistory();
        // The warm-up is spread only while the history is settled (at least 48 frames since the last restart): the first frame of Play was
        // drawn at the old size in a hidden tab, and when the size changed on the next frame the history was only one frame old, so the
        // first visible frames came unsettled
        m_SizeOnlyRebuild = sizeOnly && m_FrameIndex >= m_LastTemporalStartFrame + 48u;
        if (carryTAA)
        {
            m_HistoryValid = true;
            m_HasPrevViewProj = true;
            m_TAACarryPending = true;
        }
        if (carryTAAU)
        {
            m_TAAUValid = true;
            m_HasPrevViewProj = true;
            m_TAAUCarryPending = true;
        }
        m_Width = width;
        m_Height = height;
        m_Samples = samples;
        m_HasNormals = wantNormals;
        m_HasAlbedo = wantAlbedo;
        m_HasShadowMask = wantShadowMask;
        m_HasIndirect = wantIndirect;
        m_Direct = direct;
        m_TileSamples = tileSamples;
        DestroyTileFramebuffer();

        FramebufferSpecification spec;
        spec.Width = width;
        spec.Height = height;
        // Extra colour attachments while SSR / SSGI are on: the PBR shaders write the normal / roughness /
        // metallic and the albedo
        if (m_HasIndirect)
            spec.Attachments = { FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::R8,
                                 FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::SceneDepth };
        else if (m_HasShadowMask)
            spec.Attachments = { FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::R8,
                                 FramebufferTextureFormat::SceneDepth };
        else if (m_HasAlbedo)
            spec.Attachments = { FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::SceneDepth };
        else if (m_HasNormals)
            spec.Attachments = { FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::SceneDepth };
        else
            spec.Attachments = { FramebufferTextureFormat::RGBA16F, FramebufferTextureFormat::SceneDepth };
        if (m_Direct && m_TileSamples > 1)
            spec.Attachments = { FramebufferTextureFormat::RGBA8 };   // the depth is in the tile framebuffer
        else if (m_Direct)
            spec.Attachments = { FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::SceneDepth };
        spec.Samples = samples;
        // 347 / 350 / 346: when targets were deleted and new ones allocated, AMD Polaris (radeonsi, Mesa 25.3) did not draw some of the
        // scene's objects (the pyramid, the walls, the stairs; their shadows stayed) or screen tiles in some frames in the first second.
        // The driver gives the deleted buffers to new allocations within ~0.5 s; with frequent switches like FSR AA + NIS <-> EQAA (the
        // internal resolution changes too) the corruption became more frequent, and less so as the intervals grew. The old set is kept
        // waiting in the pool and reused when switching back: no new allocation is made at all
        m_ScenePool.push_back({ m_SceneFramebuffer, m_ResolvedFramebuffer, m_PoolClock });
        m_SceneFramebuffer.reset();
        m_ResolvedFramebuffer.reset();
        auto sameSpec = [](const FramebufferSpecification& a, const FramebufferSpecification& b) {
            if (a.Width != b.Width || a.Height != b.Height || a.Samples != b.Samples || a.Attachments.Attachments.size() != b.Attachments.Attachments.size())
                return false;
            for (size_t k = 0; k < a.Attachments.Attachments.size(); ++k)
                if (a.Attachments.Attachments[k].TextureFormat != b.Attachments.Attachments[k].TextureFormat)
                    return false;
            return true;
        };
        for (size_t k = 0; k < m_ScenePool.size(); ++k)
            if (m_ScenePool[k].Scene && sameSpec(m_ScenePool[k].Scene->GetSpecification(), spec))
            {
                m_SceneFramebuffer = m_ScenePool[k].Scene;
                m_OpaqueSyncFrames = 1;   // Liste 1 item 8: a set back from the pool races too
                m_ResolvedFramebuffer = m_ScenePool[k].Resolved;
                m_ScenePool.erase(m_ScenePool.begin() + (std::ptrdiff_t)k);
                break;
            }
        m_ScenePool.erase(std::remove_if(m_ScenePool.begin(), m_ScenePool.end(), [](const PooledScene& p) { return !p.Scene; }), m_ScenePool.end());
        if (!m_SceneFramebuffer)
        {
            // The driver race only at the first use of newly allocated targets (f016b689): the GPU is not waited for on a set
            // returning from the pool. 386: it used to be waited for on every rebuild; 20-50 ms over 3 frames when leaving Maximize
            // On Play (the old size in the pool)
            m_SyncAfterRebuild = 3; m_OpaqueSyncFrames = 1;
            m_SceneFramebuffer = Framebuffer::Create(spec);
            if (samples > 1)
            {
                FramebufferSpecification resolved = spec;
                resolved.Samples = 1;
                m_ResolvedFramebuffer = Framebuffer::Create(resolved);
            }
        }

        if (m_Direct)
        {
            if (m_TileSamples > 1 && !CreateTileFramebuffer(m_TileSamples))
            {
                CQ_CORE_WARN("PostProcess: this device cannot resolve in its tile memory; the scene is drawn into a multisampled target");
                m_TileFailed = true;
                EnsureTargets(width, height);
                return;
            }
            // Nothing is made out of the image: the passes' targets go back to the pool (a phone's memory)
            for (RenderTarget* rt : { &m_AO, &m_AOFull, &m_AOBlur, &m_LDR, &m_SMAAEdges, &m_SMAAWeights, &m_Temp, &m_Temp2 })
                DestroyTarget(*rt);
            m_CoverageSamples = 0;
            return;
        }

        const uint32_t halfW = std::max(width / 2, 1u);
        const uint32_t halfH = std::max(height / 2, 1u);
        // 326: SSAO at full resolution (like the "Full Resolution" option of Godot / HDRP, Unreal's full-resolution composite). At half
        // resolution the noise pattern grew twice as large on screen, and the blur erasing it spread over ~10 pixels: in the AO view the
        // surroundings of the distant cubes and the stairs were blurry with a grey halo. Ray-traced AO (expensive per ray) stays at half
        // resolution; both are upsampled depth-aware (Include/AOUpsample.glsl)
        CreateTarget(m_AO, halfW, halfH, GL_R8);
        CreateTarget(m_AOFull, width, height, GL_R8);
        CreateTarget(m_AOBlur, width, height, GL_R8);

        CreateTarget(m_LDR, width, height, GL_RGBA8);
        CreateTarget(m_SMAAEdges, width, height, GL_RGBA8);
        CreateTarget(m_SMAAWeights, width, height, GL_RGBA8);
        CreateTarget(m_Temp, width, height, GL_RGBA8);
        CreateTarget(m_Temp2, width, height, GL_RGBA8);

        // The EQAA / CSAA framebuffer (a copy of the scene target's attachments with coverage
        // samples)
        if (m_CoverageFramebuffer)
        {
            m_CoveragePool.push_back({ m_CoverageFramebuffer, m_CoverageRenderbuffers, m_CoverageFormats, m_CoverageWidth, m_CoverageHeight,
                                       m_CoverageSamples, m_CoverageColorSamples, m_CoverageNV, m_PoolClock });
            m_CoverageFramebuffer = 0;
            m_CoverageRenderbuffers.clear();
        }
        DestroyCoverageFramebuffer();
        m_CoverageSamples = 0;
        if (m_WantCoverageSamples > 0)
        {
            if (CreateCoverageFramebuffer(width, height))
                m_CoverageSamples = m_WantCoverageSamples;
            else
            {
                CQ_CORE_WARN("PostProcess: could not create the coverage-sampled (EQAA / CSAA) framebuffer; anti-aliasing is off");
                m_WantCoverageSamples = 0;
            }
        }
    }

    bool PostProcessStack::CreateCoverageFramebuffer(uint32_t width, uint32_t height)
    {
        const AntiAliasing::Caps& caps = AntiAliasing::GetRealCaps();
        const uint32_t coverage = m_WantCoverageSamples;
        // The colour storage samples are half of the coverage (EQAA 8 coverage / 4 colour; CSAA 16
        // coverage / 8 colour)
        const uint32_t color = std::max(1u, coverage / 2);
        m_CoverageNV = !caps.AMDAdvancedMS && caps.NVCoverage;
        if (!caps.AMDAdvancedMS && !caps.NVCoverage)
            return false;
        std::vector<GLenum> formats = { GL_RGBA16F };
        if (m_HasNormals) formats.push_back(GL_RGBA16F);
        if (m_HasAlbedo) formats.push_back(GL_RGBA8);
        if (m_HasShadowMask) formats.push_back(GL_R8);
        if (m_HasIndirect) formats.push_back(GL_RGBA16F);
        for (size_t k = 0; k < m_CoveragePool.size(); ++k)
        {
            auto& c = m_CoveragePool[k];
            if (c.W == width && c.H == height && c.Coverage == coverage && c.Color == color && c.NV == m_CoverageNV && c.Formats == formats)
            {
                m_CoverageFramebuffer = c.Fbo;
                m_CoverageRenderbuffers = c.Rbs;
                m_CoverageColorSamples = color;
                m_CoverageFormats = formats;
                m_CoverageWidth = width;
                m_CoverageHeight = height;
                m_CoveragePool.erase(m_CoveragePool.begin() + (std::ptrdiff_t)k);
                return true;
            }
        }
        m_CoverageFormats = formats;
        m_CoverageWidth = width;
        m_CoverageHeight = height;
        m_SyncAfterRebuild = 3; m_OpaqueSyncFrames = 1;   // a new allocation: the driver race at first use (f016b689)
        glCreateFramebuffers(1, &m_CoverageFramebuffer);
        std::vector<GLenum> drawBuffers;
        for (size_t i = 0; i <= formats.size(); ++i)
        {
            const bool depth = i == formats.size();
            GLuint rb = 0;
            glCreateRenderbuffers(1, &rb);
            const GLenum fmt = depth ? SceneDepth::Format() : formats[i];
            if (m_CoverageNV)
            {
                glBindRenderbuffer(GL_RENDERBUFFER, rb);
                glRenderbufferStorageMultisampleCoverageNV(GL_RENDERBUFFER, (GLsizei)coverage, (GLsizei)(depth ? coverage : color), fmt, (GLsizei)width, (GLsizei)height);
                glBindRenderbuffer(GL_RENDERBUFFER, 0);
            }
            else
            {
                // In depth / stencil the storage samples must equal the coverage
                // (AMD_framebuffer_multisample_advanced)
                glNamedRenderbufferStorageMultisampleAdvancedAMD(rb, (GLsizei)coverage, (GLsizei)(depth ? coverage : color), fmt, (GLsizei)width, (GLsizei)height);
            }
            glNamedFramebufferRenderbuffer(m_CoverageFramebuffer, depth ? GL_DEPTH_STENCIL_ATTACHMENT : (GLenum)(GL_COLOR_ATTACHMENT0 + i), GL_RENDERBUFFER, rb);
            if (!depth)
                drawBuffers.push_back((GLenum)(GL_COLOR_ATTACHMENT0 + i));
            m_CoverageRenderbuffers.push_back(rb);
        }
        glNamedFramebufferDrawBuffers(m_CoverageFramebuffer, (GLsizei)drawBuffers.size(), drawBuffers.data());
        SceneDepth::Mark(m_CoverageFramebuffer);
        const GLenum status = glCheckNamedFramebufferStatus(m_CoverageFramebuffer, GL_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE)
        {
            CQ_CORE_WARN("PostProcess: {0} framebuffer incomplete (0x{1:x}), coverage {2} / color {3}", m_CoverageNV ? "CSAA" : "EQAA", (unsigned)status, coverage, color);
            DestroyCoverageFramebuffer();
            return false;
        }
        m_CoverageColorSamples = color;
        CQ_CORE_INFO("PostProcess: {0} {1} coverage / {2} color samples ({3}x{4})", m_CoverageNV ? "CSAA" : "EQAA", coverage, color, width, height);
        return true;
    }

    void PostProcessStack::DestroyCoverageFramebuffer()
    {
        if (!m_CoverageRenderbuffers.empty())
            glDeleteRenderbuffers((GLsizei)m_CoverageRenderbuffers.size(), m_CoverageRenderbuffers.data());
        m_CoverageRenderbuffers.clear();
        if (m_CoverageFramebuffer)
            glDeleteFramebuffers(1, &m_CoverageFramebuffer);
        m_CoverageFramebuffer = 0;
    }

    void PostProcessStack::EnsureSMAATextures()
    {
        if (m_SMAAAreaTex && m_SMAASearchTex)
            return;
        // The rows are uploaded in memory order (v = 0 the first row); the SMAA code expects this layout with its own
        // coordinate computation
        glCreateTextures(GL_TEXTURE_2D, 1, &m_SMAAAreaTex);
        glTextureStorage2D(m_SMAAAreaTex, 1, GL_RG8, AREATEX_WIDTH, AREATEX_HEIGHT);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTextureSubImage2D(m_SMAAAreaTex, 0, 0, 0, AREATEX_WIDTH, AREATEX_HEIGHT, GL_RG, GL_UNSIGNED_BYTE, areaTexBytes);
        glTextureParameteri(m_SMAAAreaTex, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(m_SMAAAreaTex, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(m_SMAAAreaTex, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(m_SMAAAreaTex, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glCreateTextures(GL_TEXTURE_2D, 1, &m_SMAASearchTex);
        glTextureStorage2D(m_SMAASearchTex, 1, GL_R8, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT);
        glTextureSubImage2D(m_SMAASearchTex, 0, 0, 0, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, GL_RED, GL_UNSIGNED_BYTE, searchTexBytes);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTextureParameteri(m_SMAASearchTex, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(m_SMAASearchTex, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(m_SMAASearchTex, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(m_SMAASearchTex, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }

    void PostProcessStack::EnsureNISResources()
    {
        if (m_NISCoefScaler && m_NISCoefUSM && m_NISConstants)
            return;
        // One phase per row (64), 8 coefficients per row = 2 RGBA32F texels (the layout in the NIS
        // sample)
        auto makeCoef = [](uint32_t& tex, const float (*coef)[kFilterSize]) {
            glCreateTextures(GL_TEXTURE_2D, 1, &tex);
            glTextureStorage2D(tex, 1, GL_RGBA32F, (GLsizei)(kFilterSize / 4), (GLsizei)kPhaseCount);
            glTextureSubImage2D(tex, 0, 0, 0, (GLsizei)(kFilterSize / 4), (GLsizei)kPhaseCount, GL_RGBA, GL_FLOAT, coef);
            glTextureParameteri(tex, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(tex, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(tex, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(tex, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        };
        makeCoef(m_NISCoefScaler, coef_scale);
        makeCoef(m_NISCoefUSM, coef_usm);
        glCreateBuffers(1, &m_NISConstants);
        glNamedBufferStorage(m_NISConstants, sizeof(NISConfig), nullptr, GL_DYNAMIC_STORAGE_BIT);
    }

    void PostProcessStack::DestroyCMAA2Resources()
    {
        if (m_CMAA2Edges) glDeleteTextures(1, &m_CMAA2Edges);
        if (m_CMAA2Heads) glDeleteTextures(1, &m_CMAA2Heads);
        for (uint32_t& b : m_CMAA2Buffers)
            if (b) glDeleteBuffers(1, &b);
        m_CMAA2Edges = m_CMAA2Heads = 0;
        for (uint32_t& b : m_CMAA2Buffers)
            b = 0;
        m_CMAA2Width = m_CMAA2Height = 0;
    }

    void PostProcessStack::EnsureCMAA2Resources(uint32_t width, uint32_t height)
    {
        if (m_CMAA2Edges && m_CMAA2Width == width && m_CMAA2Height == height)
            return;
        DestroyCMAA2Resources();
        m_CMAA2Width = width;
        m_CMAA2Height = height;
        // Edges: the 4-bit edge info of two pixels in one texel (half width); list heads: per 2x2 quad
        glCreateTextures(GL_TEXTURE_2D, 1, &m_CMAA2Edges);
        glTextureStorage2D(m_CMAA2Edges, 1, GL_R32UI, (GLsizei)((width + 1) / 2), (GLsizei)height);
        glCreateTextures(GL_TEXTURE_2D, 1, &m_CMAA2Heads);
        glTextureStorage2D(m_CMAA2Heads, 1, GL_R32UI, (GLsizei)((width + 1) / 2), (GLsizei)((height + 1) / 2));
        const uint32_t clearHead = 0xFFFFFFFFu;
        glClearTexImage(m_CMAA2Heads, 0, GL_RED_INTEGER, GL_UNSIGNED_INT, &clearHead);
        const GLsizeiptr pixels = (GLsizeiptr)width * (GLsizeiptr)height;
        const GLsizeiptr quads = (GLsizeiptr)((width + 1) / 2) * (GLsizeiptr)((height + 1) / 2);
        const GLsizeiptr sizes[5] = {
            pixels * 4,    // shape candidates (at most one per pixel)
            quads * 4,     // deferred blend locations (at most one per quad)
            pixels * 8,    // blend items (uvec2; the shader skips if it overflows)
            16 * 4,        // counters
            4 * 4          // indirect dispatch arguments
        };
        glCreateBuffers(5, m_CMAA2Buffers);
        for (int i = 0; i < 5; ++i)
        {
            glNamedBufferStorage(m_CMAA2Buffers[i], sizes[i], nullptr, GL_DYNAMIC_STORAGE_BIT);
            const uint32_t zero = 0;
            glClearNamedBufferData(m_CMAA2Buffers[i], GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
        }
    }

    void PostProcessStack::RunCMAA2(uint32_t texture)
    {
        auto edges = PostProcess::GetShader("CMAA2Edges");
        auto args = PostProcess::GetShader("CMAA2Args");
        auto process = PostProcess::GetShader("CMAA2Process");
        auto apply = PostProcess::GetShader("CMAA2Apply");
        if (!Valid(edges) || !Valid(args) || !Valid(process) || !Valid(apply))
            return;
        EnsureCMAA2Resources(m_Width, m_Height);
        // Bindings (the same as the HLSL registers): images u0 colour, u1 edges, u5 list heads; buffers u2 candidates,
        // u3 locations, u4 items, u6 counters, u7 indirect arguments; the colour texture t0 -> texture unit 8
        glBindImageTexture(0, texture, 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA8);
        glBindImageTexture(1, m_CMAA2Edges, 0, GL_FALSE, 0, GL_READ_WRITE, GL_R32UI);
        glBindImageTexture(5, m_CMAA2Heads, 0, GL_FALSE, 0, GL_READ_WRITE, GL_R32UI);
        const GLuint ssboBinding[5] = { 2, 3, 4, 6, 7 };
        for (int i = 0; i < 5; ++i)
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ssboBinding[i], m_CMAA2Buffers[i]);
        glBindTextureUnit(8, texture);
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, m_CMAA2Buffers[4]);
        // The engine's shader path removes the image / sampler layout(binding) (assigned by name): the units in every kernel
        auto bindUnits = [](const std::shared_ptr<Shader>& sh)
        {
            sh->SetInt("g_inoutColorWriteonly", 0);
            sh->SetInt("g_workingEdges", 1);
            sh->SetInt("g_workingDeferredBlendItemListHeads", 5);
            sh->SetInt("SPIRV_Cross_Combinedg_inoutColorReadonlySPIRV_Cross_DummySampler", 8);
        };
        const GLbitfield storage = GL_SHADER_STORAGE_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT;
        // 1) Edge detection: 16x16 threads, 14x14 of them (except the border strip) process 2x2 pixels (28x28
        // pixels / group)
        edges->Bind();
        bindUnits(edges);
        glDispatchCompute((m_Width + 27) / 28, (m_Height + 27) / 28, 1);
        glMemoryBarrier(storage);
        // 2) The indirect dispatch arguments for the shape candidates
        args->Bind();
        glDispatchCompute(2, 1, 1);
        glMemoryBarrier(storage | GL_COMMAND_BARRIER_BIT);
        // 3) Candidates: the shapes are traced, the blend colours to the deferred list
        process->Bind();
        bindUnits(process);
        glDispatchComputeIndirect(0);
        glMemoryBarrier(storage);
        // 4) The arguments for the deferred application (the counters are reset for the next frame)
        args->Bind();
        glDispatchCompute(1, 2, 1);
        glMemoryBarrier(storage | GL_COMMAND_BARRIER_BIT);
        // 5) The blend colours are written into the image (unchanged pixels stay as they are)
        apply->Bind();
        bindUnits(apply);
        glDispatchComputeIndirect(0);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, 0);
        for (GLuint unit : { 0u, 1u, 5u })
            glBindImageTexture(unit, 0, 0, GL_FALSE, 0, GL_READ_ONLY, GL_R32UI);
        for (int i = 0; i < 5; ++i)
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ssboBinding[i], 0);
        glBindTextureUnit(8, 0);
        Renderer::GetStats().PostProcessPasses += 5;
    }

    PostProcessStack::SceneConfig PostProcessStack::WantedSceneConfig() const
    {
        SceneConfig c;
        c.RenderScale = m_PointUpscale ? 1.0f : m_WantRenderScale;
        c.Samples = m_WantSamples;
        c.CoverageSamples = m_WantCoverageSamples;
        c.TAAVariant = m_WantTAAVariant;
        c.Jitter = m_WantTAA && !m_HoldTemporalHistory;
        c.SampleShading = m_WantSampleShading;
        c.TXAA = m_WantTXAA;
        c.MultisampleTAA = m_WantMultisampleTAA;
        c.Stability = m_WantStability;
        c.Normals = m_WantNormals;
        c.Albedo = m_WantAlbedo;
        c.Geometry = m_WantGeometry;
        c.Indirect = m_WantIndirect;
        c.Direct = m_WantDirect;
        return c;
    }

    void PostProcessStack::BeginScene(uint32_t width, uint32_t height)
    {
        PassSplit::End();   // a view without post-processing drawn before this one leaves it open
        // 390: the same view drawn again in the same application frame (the warm-up draws after a temporal restart, a redraw at a new
        // size, the disocclusion warm-up): the commands of the previous drawing are sent to the GPU first (glFlush, no wait). In the
        // warm-up at Play (16 back-to-back draws of the Viewport in one frame) AMD Polaris (radeonsi, Mesa 25.3) sometimes reprojected the
        // history with a wrong depth: the pyramid looked semi-transparent with doubled edges, the floor and the grid's axis line showed
        // through it, and the settled history kept this for ~80 frames. The CPU side (the draws, their transforms, every TAA decision) was
        // identical in the good and the broken runs. Play test: 4 of 8 runs broken without this, 0 of 14 with it (a glFinish here fixed it
        // too, but made the maximize / restore frames up to 23 ms longer). Only for these extra draws and on a real OpenGL driver
        {
            static std::unordered_map<const PostProcessStack*, uint64_t> s_LastBeginFrame;
            const uint64_t frame = TimeManager::GetFrameCount();
            auto [it, inserted] = s_LastBeginFrame.try_emplace(this, frame);
            if (!inserted && it->second == frame && RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL && FlushBeforeRedraw())
                glFlush();
            it->second = frame;
        }
        width = std::max(width, 1u);
        height = std::max(height, 1u);
        m_BeganConfig = WantedSceneConfig();
        m_BeganConfigValid = true;
        m_IndirectClearPending = true;
        // The internal resolution: large with supersampling (SSAA / OGSSAA / FSAA), small with the upscalers (FSR / NIS / CAS); the
        // last pass filters into the output (downscaling or EASU / CAS upscaling)
        m_OutputWidth = width;
        m_OutputHeight = height;
        m_RenderScale = m_PointUpscale ? 1.0f : m_WantRenderScale;
        GLint maxTex = 8192;
        glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
        const uint32_t limit = (uint32_t)std::min(maxTex, 8192);
        const uint32_t iw = std::clamp((uint32_t)std::lround((double)width * m_RenderScale), 1u, limit);
        const uint32_t ih = std::clamp((uint32_t)std::lround((double)height * m_RenderScale), 1u, limit);
        EnsureTargets(iw, ih);
        // The particles' reactive mask (BeginReactiveDraw) exists for as long as a temporal filter can read it, created here before the
        // scene pass (CreateTarget leaves framebuffer 0 bound). Made lazily by the first particle of a mode (a shot's muzzle flash), the
        // new allocation landed in the middle of that frame's scene pass and on radeonsi the shot frame sometimes showed 16 px blocks of
        // the sky over the ceiling (the first-use race of f016b689; ceiling_fire_whitening)
        if ((m_WantTAA && !m_HoldTemporalHistory) || m_WantStability)
            EnsureTarget(m_Reactive, m_Width, m_Height, GL_R8);
        // 397: the separate translucency copies, also before the scene pass (the same first-use race)
        const bool separateTranslucency = m_WantSeparateTranslucency && m_WantTAA && !m_HoldTemporalHistory && m_Samples <= 1 && m_CoverageSamples == 0;
        if (separateTranslucency)
        {
            EnsureTarget(m_TranslucencyBefore, m_Width, m_Height, GL_RGBA16F);
            EnsureTarget(m_TranslucencyAfter, m_Width, m_Height, GL_RGBA16F);
            EnsureTarget(m_ReactiveBeforeParticles, m_Width, m_Height, GL_R8);
            EnsureTarget(m_TAAOpaqueInput, m_Width, m_Height, GL_RGBA16F);
            EnsureTarget(m_ParticleTransmittance, m_Width, m_Height, GL_R16F);
            if (!m_WantSeparateTranslucencyLDR)
            {
                EnsureTarget(m_TranslucencyHistory[0], m_Width, m_Height, GL_RGBA16F);
                EnsureTarget(m_TranslucencyHistory[1], m_Width, m_Height, GL_RGBA16F);
            }
            else if (m_LDR.Texture)
            {
                EnsureTarget(m_LDRUnlit, m_LDR.Width, m_LDR.Height, GL_RGBA8);   // RenderLDRSplit's composite target
                EnsureTarget(m_LDRLayer[0], m_Width, m_Height, GL_RGBA16F);     // ResolveLDRParticleLayer's targets
                EnsureTarget(m_LDRLayer[1], m_Width, m_Height, GL_RGBA16F);
            }
        }
        if (m_CoverageFramebuffer && m_CoverageSamples > 0)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, m_CoverageFramebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            // A depth buffer that is only cleared and never drawn into (a 2D scene) made the graphics card read address 0 in every frame when the resolve
            // copies it (radeonsi, RX 580: "GPU fault detected" in the kernel's log). One pixel that is really written is enough; the scene's own clear follows
            const float farthest = 1.0f;
            glEnable(GL_SCISSOR_TEST);
            glScissor(0, 0, 1, 1);
            glDepthMask(GL_TRUE);
            glClearBufferfv(GL_DEPTH, 0, &farthest);
            glDisable(GL_SCISSOR_TEST);
        }
        else
            BindSceneTarget();
        // SGSSAA / RGSS: the fragment shader runs separately on every MSAA sample (real supersampling)
        m_SampleShading = m_WantSampleShading && m_Samples > 1 && AntiAliasing::GetRealCaps().SampleShading;
        if (m_SampleShading)
        {
            glEnable(GL_SAMPLE_SHADING);
            glMinSampleShading(1.0f);
        }
        m_TXAA = m_WantTXAA && m_Samples > 1;
        m_MultisampleTAA = m_WantMultisampleTAA && (m_Samples > 1 || m_CoverageSamples > 0);
        m_TAAVariant = m_WantTAAVariant;
        s_Current = this;
        m_ReactiveUsed = false;
        m_SceneDepthCopied = false;
        m_TranslucencyArmed = false;
        m_TranslucencyCaptured = false;
        m_TranslucencyDone = false;
        m_ReactiveBeforeUsed = false;
        m_LDRSplitParticles = false;
        // Temporal AA: a 16-frame subpixel jitter with the Halton(2,3) sequence. 8 positions split the coverage of small objects /
        // edges in a small window into 8 coarse steps (a slight staircase); since the accumulation is long when still, the mean of
        // 16 is taken
        // In the debug view (275) the jitter is off; the scene target's attachments stay as in the last lit frame
        m_JitterActive = m_WantTAA && !m_HoldTemporalHistory;
        m_StabilityActive = m_WantStability;
        if (!m_StabilityActive)
            m_StabValid = false;
        if (m_JitterActive)
        {
            glm::vec2 pixel;
            if (m_TAAVariant == 1)
            {
                // TSAA: two positions (a diagonal quincunx layout), changing every other frame
                pixel = (m_FrameIndex & 1u) ? glm::vec2(0.25f, -0.25f) : glm::vec2(-0.25f, 0.25f);
            }
            else if (m_TAAVariant == 3)
            {
                // SMAA T2x: two positions (±0.25 pixels diagonal), matching SMAA's subsample indices (RunFinal)
                pixel = SMAAT2xJitter(m_FrameIndex);
            }
            else if (m_TAAVariant == 4)
            {
                // FSR 2: the SDK's jitter sequence (phase count 8 x (output / internal)²)
                pixel = FSR2Upscaler::JitterOffset(m_FrameIndex, m_Width, m_FSR2AtRenderRes ? m_Width : std::max(m_OutputWidth, m_Width));
            }
            else
            {
                // TAA: Halton(2,3) 16 positions; TSSAA (8TX): the first 8 positions
                // TAAU (internal resolution < 1): the phase count is 8 x scale² so that as many different samples fall on every
                // output pixel as with native TAA (the recommendation of FSR 2 / DLSS; 18 in Quality mode, 24 Balanced, 32
                // Performance). With 16 fixed phases a third as many samples per output pixel as native TAA accumulated (330 / 314:
                // the wall top's edge was more stair-stepped than native TAA)
                const uint32_t count = m_TAAVariant == 2 ? 8u : JitterPhaseCount();
                pixel = HaltonJitter(m_FrameIndex % count);
            }
            m_JitterNDC = pixel * 2.0f / glm::vec2((float)m_Width, (float)m_Height);
        }
        else
            m_JitterNDC = glm::vec2(0.0f);
    }

    bool PostProcessStack::IsSceneDrawTarget(uint32_t framebuffer) const
    {
        return framebuffer == m_SceneFramebuffer->GetRendererID() || (m_CoverageSamples > 0 && framebuffer == m_CoverageFramebuffer)
               || (m_TileFramebuffer != 0 && framebuffer == m_TileFramebuffer);
    }

    void PostProcessStack::ApplyCurrentJitter(glm::mat4& viewProjection)
    {
        glm::vec2 jitter;
        if (!GetCurrentJitter(jitter))
            return;
        for (int c = 0; c < 4; ++c)
        {
            viewProjection[c][0] += jitter.x * viewProjection[c][3];
            viewProjection[c][1] += jitter.y * viewProjection[c][3];
        }
    }

    bool PostProcessStack::GetCurrentJitter(glm::vec2& outNDC)
    {
        if (!s_Current || !s_Current->m_JitterActive || !s_Current->m_SceneFramebuffer || (s_Current->m_Samples > 1 && !s_Current->m_TXAA && !s_Current->m_MultisampleTAA))
            return false;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        if (!s_Current->IsSceneDrawTarget((uint32_t)drawFBO))
            return false;
        outNDC = s_Current->m_JitterNDC;
        return true;
    }

    bool PostProcessStack::WantsMotionData()
    {
        if (!s_Current || !s_Current->m_SceneFramebuffer)
            return false;
        const bool temporal = s_Current->m_JitterActive && (s_Current->m_Samples <= 1 || s_Current->m_TXAA || s_Current->m_MultisampleTAA);
        if (!temporal && !s_Current->m_StabilityActive)
            return false;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        return s_Current->IsSceneDrawTarget((uint32_t)drawFBO);
    }

    bool PostProcessStack::WantsOpaqueDrawSync()
    {
        if (!s_Current || s_Current->m_OpaqueSyncFrames <= 0 || !s_Current->m_SceneFramebuffer || RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL)
            return false;
        if (!GetRebuildSync())
            return false;   // r.RebuildSync 0 turns the whole rebuild measure off (the wait and the barriers)
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        return s_Current->IsSceneDrawTarget((uint32_t)drawFBO);
    }

    bool PostProcessStack::IsStabilityActive()
    {
        if (!s_Current || !s_Current->m_StabilityActive || !s_Current->m_SceneFramebuffer)
            return false;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        return (uint32_t)drawFBO == s_Current->m_SceneFramebuffer->GetRendererID();
    }

    bool PostProcessStack::IsCameraStill(const glm::mat4& now) const
    {
        if (!m_HasPrevViewProj)
            return false;
        bool same = true;
        for (int c = 0; c < 4 && same; ++c)
            for (int r = 0; r < 4; ++r)
                if (std::abs(now[c][r] - m_PrevViewProj[c][r]) > 1e-6f * std::max(1.0f, std::abs(now[c][r])))
                {
                    same = false;
                    break;
                }
        if (same)
            return true;
        const glm::mat4 inv = glm::inverse(now);
        const glm::vec2 half(0.5f * (float)std::max(m_Width, 1u), 0.5f * (float)std::max(m_Height, 1u));
        const float kStillPx = 0.05f;
        for (const float z : { 0.9f, 0.99f, 0.9999f })
            for (const glm::vec2 c : { glm::vec2(-1.0f, -1.0f), glm::vec2(1.0f, -1.0f), glm::vec2(-1.0f, 1.0f), glm::vec2(1.0f, 1.0f), glm::vec2(0.0f) })
            {
                glm::vec4 w = inv * glm::vec4(c, z, 1.0f);
                if (std::abs(w.w) < 1e-12f)
                    return false;
                w /= w.w;
                const glm::vec4 p = m_PrevViewProj * w;
                if (p.w <= 1e-6f)
                    return false;
                const glm::vec2 shift = (glm::vec2(p) / p.w - c) * half;
                if (std::abs(shift.x) > kStillPx || std::abs(shift.y) > kStillPx)
                    return false;
            }
        return true;
    }

    bool PostProcessStack::IsFieldOfViewWidening(const glm::mat4& now) const
    {
        if (!m_HasPrevViewProj)
            return false;
        // A world point at this frame's NDC c was at s * c in the previous frame for every depth (no parallax: the camera did not
        // move), with the same s on both axes and the centre in place (it did not turn); s > 1: the image shrinks
        const glm::mat4 inv = glm::inverse(now);
        const glm::vec2 half(0.5f * (float)std::max(m_Width, 1u), 0.5f * (float)std::max(m_Height, 1u));
        const float kPx = 0.05f;
        float scale = 0.0f;
        bool first = true;
        for (const float z : { 0.9f, 0.99f, 0.9999f })
            for (const glm::vec2 c : { glm::vec2(0.0f), glm::vec2(-1.0f, -1.0f), glm::vec2(1.0f, -1.0f), glm::vec2(-1.0f, 1.0f), glm::vec2(1.0f, 1.0f) })
            {
                glm::vec4 w = inv * glm::vec4(c, z, 1.0f);
                if (std::abs(w.w) < 1e-12f)
                    return false;
                w /= w.w;
                const glm::vec4 p = m_PrevViewProj * w;
                if (p.w <= 1e-6f)
                    return false;
                const glm::vec2 q = glm::vec2(p) / p.w;
                if (c == glm::vec2(0.0f))
                {
                    if (std::abs(q.x) * half.x > kPx || std::abs(q.y) * half.y > kPx)
                        return false;
                    continue;
                }
                if (first)
                {
                    scale = q.x / c.x;
                    first = false;
                }
                if (std::abs(q.x - scale * c.x) * half.x > kPx || std::abs(q.y - scale * c.y) * half.y > kPx)
                    return false;
            }
        return scale > 1.0f + 1e-5f;
    }

    namespace
    {
        // The shadow volumes of moving / deleted shadow casters in which the held picture is released (FSR2Hold.cqsh, 291), and the same ones for its tiles
        const std::vector<glm::vec4>& HoldShadowBoxes(const PostProcessStack* view, glm::vec3& towardSun)
        {
            static std::vector<glm::vec4> s_Boxes;
            towardSun = glm::vec3(0.0f, 1.0f, 0.0f);
            if (!Renderer3D::GetMovingShadowBoxes(view, s_Boxes, towardSun))
                s_Boxes.clear();
            MergeShadowBoxes(s_Boxes, 32);
            return s_Boxes;
        }
    }

    // What the 5x5 of FSR2Hold.cqsh and the 3x3 of TAAU look for around a pixel, per 4x4 internal pixels (MotionTiles.cqsh). Once per frame; 0: not available
    uint32_t PostProcessStack::RunMotionTiles(uint32_t mask, uint32_t reactive, bool maskReactive)
    {
        if (m_MotionTilesFrame == m_FrameIndex + 1 && m_MotionTiles.Texture)
            return m_MotionTiles.Texture;
        auto shader = PostProcess::GetShader(mask ? "MotionTilesMask" : "MotionTiles");
        const uint32_t depth = GetSceneDepthTexture();
        if (!Valid(shader) || !depth || (m_FinalHasVelocity && (m_Velocity.Width != m_Width || m_Velocity.Height != m_Height)))
            return 0;
        CQ_PROFILE_GPU("Motion Tiles");
        const uint32_t w = (m_Width + 3) / 4, h = (m_Height + 3) / 4;
        EnsureTarget(m_MotionTilesRaw, w, h, GL_RGBA32F);
        EnsureTarget(m_MotionTiles, w, h, GL_RGBA8);
        glViewport(0, 0, (GLsizei)w, (GLsizei)h);
        shader->Bind();
        shader->SetInt("u_Depth", 0);
        shader->SetInt("u_Velocity", 1);
        shader->SetInt("u_Tiles", 2);
        shader->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
        if (mask)
        {
            shader->SetInt("u_Mask", 3);
            shader->SetInt("u_HasReactive", maskReactive ? 1 : 0);
            BindTexture(3, mask);
            m_MotionTilesShadows = false;
            m_MotionTilesReactive = 0;
        }
        else
        {
            // Only the holder asks for these, and it holds nothing while the camera moves
            if (!reactive && m_ReactiveUsed)
                reactive = m_Reactive.Texture;
            const auto covers = [&](const RenderTarget& target) { return target.Texture == reactive && target.Width == m_Width && target.Height == m_Height; };
            if (!m_CameraStill || !reactive || !(covers(m_Reactive) || covers(m_ReactiveBeforeParticles) || covers(m_FSR2Reactive)))
                reactive = 0;
            shader->SetInt("u_Reactive", 3);
            shader->SetInt("u_HasReactive", reactive ? 1 : 0);
            BindTexture(3, reactive);
            m_MotionTilesReactive = reactive;
            int boxes = 0;
            if (m_CameraStill)
            {
                glm::vec3 towardSun;
                const std::vector<glm::vec4>& list = HoldShadowBoxes(this, towardSun);
                boxes = (int)(list.size() / 2);
                if (boxes > 0)
                {
                    shader->SetFloat3("u_TowardSun", towardSun);
                    shader->SetFloat4Array("u_ShadowBoxes", list.data(), (uint32_t)list.size());
                    shader->SetMat4("u_InvViewProj", m_FinalInvViewProj);
                }
            }
            shader->SetInt("u_ShadowBoxCount", boxes);
            m_MotionTilesShadows = m_CameraStill;
        }
        shader->SetFloat("u_Near", m_FinalNear);
        shader->SetFloat("u_Far", m_FinalFar);
        BindTexture(0, depth);
        BindTexture(1, m_FinalHasVelocity ? m_Velocity.Texture : 0);
        BindTexture(2, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, m_MotionTilesRaw.Framebuffer);
        shader->SetInt("u_Spread", 0);
        PostProcess::DrawFullscreenQuad();
        glBindFramebuffer(GL_FRAMEBUFFER, m_MotionTiles.Framebuffer);
        BindTexture(2, m_MotionTilesRaw.Texture);
        shader->SetInt("u_Spread", 1);
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses += 2;
        m_MotionTilesFrame = m_FrameIndex + 1;
        return m_MotionTiles.Texture;
    }

    uint32_t PostProcessStack::RunStillHold(int owner, uint32_t source, uint32_t w, uint32_t h, uint32_t reactive, uint32_t motion, bool still, bool reset)
    {
        // While the camera is still, a slow mean of the temporal upscaler's output on depth edges (thin gaps, stairs) and a short mean
        // of wobble up to 16 levels off the edges (FSR2Hold.cqsh). No averaging in a light-change frame (a muzzle flash) and near a
        // moving object; while the camera moves the pass only renews the state. owner: 1 FSR 2, 2 SGSR 2, 3 TAA (before NIS, on the path
        // without a temporal twin), 4 TAAU (before the spatial sharpener, 310)
        auto hold = PostProcess::GetShader("FSR2Hold");
        if (!Valid(hold))
        {
            m_FSR2HoldValid = false;
            return source;
        }
        // Another upscaler's state, or a state that went stale in the frames in between (another method was
        // selected), is not used
        if (m_FSR2HoldOwner != owner || m_FSR2HoldFrame + 1 != m_FrameIndex)
            m_FSR2HoldValid = false;
        m_FSR2HoldOwner = owner;
        m_FSR2HoldFrame = m_FrameIndex;
        // On the TAA output (owner 3) TAA already consumed the light change this frame
        // With FSR AA (owner 1) the FSR 2 block consumed the change before the input (354)
        const bool lightingChanged = owner == 3 ? m_TAALightingChanged : owner == 4 ? m_TAAULightingChanged
                                   : (owner == 1 && m_FSR2LightingState >= 0) ? m_FSR2LightingState == 1 : Renderer3D::ConsumeLightingChange(this);
        if (owner == 1)
            m_FSR2LightingState = -1;
        // 20 frames are waited after the camera stops: while the upscaler's history converges after motion (the edges sharpen),
        // averaging would delay this sharpening. 327 / 328: a motion where only the field of view widened (releasing the aim) does not
        // restart the count: the history stays sharp, and without the holder the gaps between the cubes blinked after the zoom
        m_FSR2HoldStillFrames = still ? m_FSR2HoldStillFrames + 1 : ((owner != 3 && IsFieldOfViewWidening(m_FinalViewProj)) ? m_FSR2HoldStillFrames : 0);
        EnsureTarget(m_FSR2Hold, w, h, GL_RGBA8);
        EnsureTarget(m_FSR2HoldState[0], w, h, GL_RGBA16F);
        EnsureTarget(m_FSR2HoldState[1], w, h, GL_RGBA16F);
        // Liste 1 item 14: nothing is held before that, and the state only takes over this frame's picture: only the last frame before the first held one is
        // needed. While the camera moves the pass was a copy of the whole picture
        if (m_FSR2HoldStillFrames < 20)
        {
            m_FSR2HoldValid = false;
            return source;
        }
        CQ_PROFILE_GPU("Still Hold");
        const uint32_t next = 1u - m_FSR2HoldIndex;
        if (!m_FSR2HoldFramebuffer[next])
            glCreateFramebuffers(1, &m_FSR2HoldFramebuffer[next]);
        const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        glNamedFramebufferDrawBuffers(m_FSR2HoldFramebuffer[next], 2, buffers);
        glNamedFramebufferTexture(m_FSR2HoldFramebuffer[next], GL_COLOR_ATTACHMENT0, m_FSR2Hold.Texture, 0);
        glNamedFramebufferTexture(m_FSR2HoldFramebuffer[next], GL_COLOR_ATTACHMENT1, m_FSR2HoldState[next].Texture, 0);
        glBindFramebuffer(GL_FRAMEBUFFER, m_FSR2HoldFramebuffer[next]);
        glViewport(0, 0, (GLsizei)w, (GLsizei)h);
        hold->Bind();
        hold->SetInt("u_Current", 0);
        hold->SetInt("u_State", 1);
        hold->SetInt("u_Depth", 2);
        hold->SetInt("u_Motion", 3);
        hold->SetInt("u_HasMotion", motion ? 1 : 0);
        hold->SetInt("u_Reactive", 4);
        hold->SetInt("u_HasReactive", reactive ? 1 : 0);
        hold->SetInt("u_Velocity", 5);
        hold->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
        const uint32_t motionTiles = still && m_Width <= w && m_Height <= h ? RunMotionTiles(0, reactive) : 0;
        glBindFramebuffer(GL_FRAMEBUFFER, m_FSR2HoldFramebuffer[next]);
        glViewport(0, 0, (GLsizei)w, (GLsizei)h);
        hold->Bind();
        hold->SetInt("u_MotionTiles", 6);
        hold->SetInt("u_HasMotionTiles", motionTiles ? 1 : 0);
        {
            // 291: pixels in the shadow volume of moving / deleted shadow casters are not held (the same boxes as TAAU): with the slow
            // mean on depth edges the holder kept the shadow a deleted cube cast on the wall as a thin line at the edge for half a second
            glm::vec3 towardSun;
            const std::vector<glm::vec4>& boxes = HoldShadowBoxes(this, towardSun);
            hold->SetInt("u_ShadowBoxCount", (int)(boxes.size() / 2));
            hold->SetFloat3("u_TowardSun", towardSun);
            hold->SetFloat4Array("u_ShadowBoxes", boxes.data(), (uint32_t)boxes.size());
            const bool byTiles = motionTiles && ConsoleSystem::Overrides().TAARegions != 0;   // (0: every pixel looks for itself, test still_hold_same_picture)
            hold->SetInt("u_HasShadowTiles", byTiles && m_MotionTilesShadows ? 1 : 0);
            hold->SetInt("u_HasReactiveTiles", byTiles && reactive && reactive == m_MotionTilesReactive ? 1 : 0);
            hold->SetMat4("u_InvViewProj", m_FinalInvViewProj);
        }
        hold->SetInt("u_LiveBackground", Renderer3D::GetBackgroundImage() ? 1 : 0);
        hold->SetInt("u_Hold", (still && m_FSR2HoldStillFrames > 20 && m_FSR2HoldValid && !reset && !lightingChanged) ? 1 : 0);
        // 358: after a light change TAAU's own output is clean (it kept its history during the flash): the hold waits briefly and restarts
        // from it (FSR2Hold.cqsh). FSR 2's output after the flash still moves, the hold keeps averaging it there (the wait made it rougher)
        hold->SetInt("u_LightWait", (lightingChanged && owner == 4) ? 1 : 0);
        hold->SetFloat2("u_Texel", glm::vec2(1.0f / (float)w, 1.0f / (float)h));
        hold->SetFloat("u_Near", m_FinalNear);
        hold->SetFloat("u_Far", m_FinalFar);
        BindTexture(0, source);
        BindTexture(1, m_FSR2HoldState[m_FSR2HoldIndex].Texture);
        BindTexture(2, GetSceneDepthTexture());
        BindTexture(3, motion);
        BindTexture(4, reactive);
        BindTexture(5, m_FinalHasVelocity ? m_Velocity.Texture : 0);
        BindTexture(6, motionTiles);
        PostProcess::DrawFullscreenQuad();
        BindTexture(6, 0);
        Renderer::GetStats().PostProcessPasses++;
        m_FSR2HoldIndex = next;
        m_FSR2HoldValid = true;
        return m_FSR2Hold.Texture;
    }

    void PostProcessStack::AlignJitterPhase(uint32_t phase)
    {
        // The phase count of the active method (as in BeginScene: TAA 16, TAAU 8 x scale² (at least 16), FSR 2 the SDK's, TSAA / SMAA T2x 2,
        // TSSAA 8). Only forward: the frame bookkeeping (last temporal start, the holder's last frame) compares unsigned indices
        uint32_t count = JitterPhaseCount();
        if (m_TAAVariant == 1 || m_TAAVariant == 3)
            count = 2u;
        else if (m_TAAVariant == 2)
            count = 8u;
        else if (m_TAAVariant == 4)
            count = FSR2Upscaler::JitterPhaseCount(m_Width, m_FSR2AtRenderRes ? m_Width : std::max(m_OutputWidth, m_Width));
        count = std::max(count, 1u);
        m_FrameIndex += ((phase % count) + count - (m_FrameIndex % count)) % count;
        ResetTemporalHistory();
        Automation::Report("JITTER phase " + std::to_string(phase % count) + " of " + std::to_string(count));
    }

    void PostProcessStack::ResetTemporalHistory()
    {
        m_HistoryValid = false;
        m_HasPrevViewProj = false;
        m_FSR2Valid = false;
        m_FSR2HoldValid = false;
        m_DLSSValid = false;
        m_XeSSValid = false;
        m_MetalFXValid = false;
        m_TAAUValid = false;
        m_SGSR2Valid = false;
        m_T2xValid = false;
        m_StabValid = false;
        m_GIHistoryValid = false;
        m_SSRHistoryValid = false;
        m_CloudHistoryValid = false;
        m_PrevDepthValid = false;
    }

    void PostProcessStack::ContinueHeldFrame()
    {
        // Only a stack that has drawn: the first draw of a view keeps its own start
        if (m_LastRunFrame == UINT64_MAX)
            return;
        m_LastRunFrame = TimeManager::GetFrameCount();
        m_LastRunSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        m_LastTime = TimeManager::GetTime();
    }

    uint32_t PostProcessStack::TakeTemporalWarmup(bool* cameraCut, bool* sizeOnly)
    {
        const bool restarted = m_TemporalRestarted;
        if (sizeOnly)
            *sizeOnly = restarted && m_SizeOnlyRebuild;
        m_SizeOnlyRebuild = false;
        // A frame drawn with the old configuration (345: in Play, even with AA off, it was drawn with the previous method's
        // jitter and looked shifted for a frame) is redrawn with the new configuration at least once
        const uint32_t stale = m_ConfigStale ? 1u : 0u;
        if (cameraCut)
            *cameraCut = m_CameraCutFrame;
        m_TemporalRestarted = false;
        m_CameraCutFrame = false;
        m_ConfigStale = false;
        // A temporal method without jitter (only the stability layer) is not warmed up: the same sample accumulates
        // again, no blinking
        if (!restarted || !m_JitterActive || m_HoldTemporalHistory)
            return stale;
        return std::max(WarmupPhases(), stale);
    }

    uint32_t PostProcessStack::TakeDisocclusionWarmup(bool objectsVanished)
    {
        // At most once every 30 shown frames: so an object disappearing every frame while editing (a visibility animation without a
        // script) does not make the view redraw as many times as the cycle every frame
        ++m_DisocclusionCalls;
        if (!objectsVanished || !m_CameraStill || !m_JitterActive || m_HoldTemporalHistory || m_DisocclusionCalls - m_LastDisocclusionWarmup < 30u)
            return 0u;
        m_LastDisocclusionWarmup = m_DisocclusionCalls;
        // 368: native TAA (the event frame went through RunTAA) re-accumulates the pixels this edit changed over the warm-up draws
        // (TAA.cqsh u_EditRestart). The event frame itself was drawn before the edit was known: one more draw completes the jitter cycle,
        // the shown frame is then the mean of all its phases (with one draw fewer it lacked one and moved by up to 6 levels a frame later)
        uint32_t phases = WarmupPhases();
        m_EditRestartIndex = 0;
        m_EditRestartLeft = 0;
        if (m_TAAResolved)
        {
            ++phases;
            m_EditRestartLeft = phases;
        }
        return phases;
    }

    uint32_t PostProcessStack::WarmupPhases() const
    {
        uint32_t phases;
        if (m_TAAVariant == 1 || m_TAAVariant == 3)
            phases = 2u;   // TSAA, SMAA T2x: two positions
        else if (m_TAAVariant == 4)
            phases = FSR2Upscaler::JitterPhaseCount(m_Width, m_FSR2AtRenderRes ? m_Width : std::max(m_OutputWidth, m_Width));
        else if (m_TAAVariant == 2)
            phases = 8u;   // TSSAA (8TX)
        else
            phases = JitterPhaseCount();
        // The TAA shader (TAA, TSAA, TSSAA, SMAA T2x, TXAA) moves a static pixel to the settled path 8 still frames after a restart
        // (TAA.cqsh: stillAge >= 8), and the flicker hold builds up over a few frames too. With the two-position TSAA / T2x the rest of the
        // cycle was a single draw: when Play was pressed without the Game tab ever drawn, in the first 7 frames, as the pixels moved from
        // the trusted / calm path to the settled path, the edges settled into place in 4-5 frames with a drift of up to 50 levels (pixels
        // changing by more than 8 levels in the 20 frames after Play 4.0 %; with 8 draws part of the edge was still on the calm path on the
        // first visible frame, 0.08 %). Drawn as many times as TAA's 16 phases, the first frame comes in settled
        if (m_TAAVariant != 4)
            phases = std::max(phases, 16u);
        // This frame is the first sample; the rest of the cycle (at most 31: a time limit at internal resolutions below 50 %,
        // the remaining samples accumulate normally)
        return std::min(phases, 32u) - 1u;
    }

    void PostProcessStack::SetHoldTemporalHistory(bool hold)
    {
        if (hold == m_HoldTemporalHistory)
            return;
        m_HoldTemporalHistory = hold;
        m_FSR2Valid = false;
        m_FSR2HoldValid = false;
        m_DLSSValid = false;
        m_XeSSValid = false;
        m_MetalFXValid = false;
        m_TAAUValid = false;
        m_SGSR2Valid = false;
        m_T2xValid = false;
        m_StabValid = false;
    }

    float PostProcessStack::GetCurrentTextureLodBias()
    {
        if (!s_Current || !s_Current->m_SceneFramebuffer)
            return 0.0f;
        const float scale = s_Current->m_RenderScale;
        // Temporal anti-aliasing at native resolution (TAA and the methods using the TAA resolve: jitter + accumulation): the history is
        // the mean of 16 jitter positions, like supersampling within the pixel. When textures were sampled from the pixel-size mip this
        // mean smoothed them once more: with TAA the ground and wall textures were 10-21 % blurrier than SSAA while walking. One mip
        // finer (the mip SSAA samples at twice the resolution): while walking the detail is at the SSAA level, the texture shimmer stays
        // below SSAA's
        const bool temporalNative = scale >= 0.999f && scale <= 1.001f && s_Current->m_JitterActive;
        if (scale >= 0.999f && !temporalNative)
            return 0.0f;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        if ((uint32_t)drawFBO != s_Current->m_SceneFramebuffer->GetRendererID())
            return 0.0f;
        if (temporalNative)
            return -1.0f;
        return std::log2(std::max(scale, 0.25f));
    }

    float PostProcessStack::GetCurrentTemporalDetailLodBias()
    {
        // 401: a temporal upscaler samples textures from the mip of the output resolution (above), one mip coarser than native TAA and
        // SSAA: with TAA + NIS the dark frame of the target board (a thin dark border in its texture, ~1 output pixel at 8 m) was blurred
        // into the white rings and looked ~11 levels lighter than SSAA, with more flicker while climbing the ramp toward it. The materials
        // take half a mip more detail where a texture is strongly minified (mip level 4-5 and up) and seen face-on (CQ_MaterialLodBias,
        // PBRForwardFragment.glsl). A full mip (native TAA's) or 3/4 fixed the frame entirely but made the board's rings flicker more
        // while climbing; without the limits the ramp's grid lines flickered more (grazing angle) and the ceiling's grid lines under the
        // bridge turned darker than SSAA (nearer textures). Only our TAAU (TAA + NIS, TAA + FSR 1 / CAS ...): FSR AA's frame was already
        // at native TAA's level, and its still image flickered more with it. Liste 1 item 7: nearer face-on textures take it too while the surface
        // slides less than ~2 pixels a frame on screen (GetCurrentCameraMotion, CQ_CameraSlidePx; not with SGSR 2, GetCurrentNearDetailLod); the darker lines came from the spatial sharpener
        // after TAAU, which is limited now (Sharpen.cqsh kSharpenerLimit)
        if (!s_Current || !s_Current->m_SceneFramebuffer || !s_Current->m_JitterActive || !s_Current->m_WantDetailLodBias)
            return 0.0f;
        if (s_Current->m_RenderScale >= 0.999f)
            return 0.0f;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        if ((uint32_t)drawFBO != s_Current->m_SceneFramebuffer->GetRendererID())
            return 0.0f;
        return -0.5f;
    }

    bool PostProcessStack::GetCurrentNearDetailLod()
    {
        return s_Current && s_Current->m_Upscaler == UpscalerMode::TAAU;
    }

    bool PostProcessStack::AreLightChangesSplit(const void* view)
    {
        return s_Current && s_Current == view && s_Current->m_LightChangesSplit;
    }

    float PostProcessStack::GetCurrentRawFrames(const glm::vec4& cameraMotion)
    {
        if (!s_Current)
            return 0.0f;
        // The camera stands: every pixel gathers the samples of the whole jitter cycle with SSAA's weights (TemporalKernel.h), and the textures have SSAA's own level. With half a mip less the
        // rings of the targets stayed pale and four standing views were 0.627 levels off SSAA with 16 samples, 0.543 with it (SSAA with 4: 0.436)
        if (s_Current->m_CameraStill && s_Current->m_TAAUValid && GetCurrentNearDetailLod())
            return 2.0f;
        if (!s_Current->m_RawKept)
            return 0.0f;
        // In a fast turn most surfaces have been in view for a few frames only: too few samples to average the finer level's noise. Turning by 400 degrees a second (7 % of the picture's
        // width a frame) the picture had up to 1.19 of SSAA's high frequency with it, 1.06 without (test viewport_turn_settle_sharpness); at 120 degrees a second (2 %) it came closer to SSAA
        const float share = cameraMotion.w / (float)std::max(s_Current->m_Width, 1u);
        return 1.0f - glm::smoothstep(0.03f, 0.06f, share);
    }

    glm::vec4 PostProcessStack::GetCurrentCameraMotion(const glm::mat4& viewProj)
    {
        if (!s_Current || !s_Current->m_HasPrevViewProj)
            return glm::vec4(0.0f);
        // The eye is the point projecting to (0, 0, k, 0) in clip space
        const auto eyeOf = [](const glm::mat4& inv) { return std::abs(inv[2].w) > 1e-12f ? glm::vec3(inv[2]) / inv[2].w : glm::vec3(0.0f); };
        const glm::mat4 inv = glm::inverse(viewProj);
        const glm::vec3 eye = eyeOf(inv), move = eye - eyeOf(glm::inverse(s_Current->m_PrevViewProj));
        // Turning: where the direction through this frame's image centre was in the previous frame (a direction: no parallax)
        const glm::vec4 centre = inv * glm::vec4(0.0f, 0.0f, 0.9f, 1.0f);
        if (std::abs(centre.w) < 1e-12f)
            return glm::vec4(move, 0.0f);
        const glm::vec4 p = s_Current->m_PrevViewProj * glm::vec4(glm::vec3(centre) / centre.w - eye, 0.0f);
        const glm::vec2 half(0.5f * (float)std::max(s_Current->m_Width, 1u), 0.5f * (float)std::max(s_Current->m_Height, 1u));
        return glm::vec4(move, p.w > 1e-6f ? glm::length(glm::vec2(p) / p.w * half) : 1e4f);
    }

    const void* PostProcessStack::GetCurrentStack()
    {
        return s_Current;
    }

    bool PostProcessStack::WantsGeometry()
    {
        PostProcessStack* st = s_Current;
        if (!st || !(st->m_WantGeometry || st->m_WantDepthReplay || st->m_WantDepthReplayTAAU) || !st->m_SceneFramebuffer)
            return false;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        return (uint32_t)drawFBO == st->m_SceneFramebuffer->GetRendererID();
    }

    void PostProcessStack::DestroySRAATargets()
    {
        if (m_SRAAFramebuffer) glDeleteFramebuffers(1, &m_SRAAFramebuffer);
        if (m_SRAANormalMS) glDeleteTextures(1, &m_SRAANormalMS);
        if (m_SRAADepthMS) glDeleteTextures(1, &m_SRAADepthMS);
        m_SRAAFramebuffer = m_SRAANormalMS = m_SRAADepthMS = 0;
        m_SRAAWidth = m_SRAAHeight = 0;
    }

    void PostProcessStack::RenderAAGeometry(const RenderCamera& camera)
    {
        m_GeometryReady = false;
        const uint32_t depth = GetSceneDepthTexture();
        const glm::mat4 viewProj = camera.Projection * camera.View;   // spatial methods: no jitter
        const glm::vec2 size((float)m_Width, (float)m_Height);
        // Camera info (SRAA linearises the depth)
        const glm::mat4& P = camera.Projection;
        if (!camera.Orthographic)
        {
            m_FinalNear = P[3][2] / (P[2][2] - 1.0f);
            m_FinalFar = P[3][2] / (P[2][2] + 1.0f);
        }
        if (m_AAMode == AntiAliasingMode::GBAA)
        {
            if (!depth)
                return;
            EnsureTarget(m_GBAAEdges, m_Width, m_Height, GL_RG16F);
            if (!m_GeometryFramebuffer)
            {
                glCreateFramebuffers(1, &m_GeometryFramebuffer);
                SceneDepth::Mark(m_GeometryFramebuffer);
            }
            glNamedFramebufferTexture(m_GeometryFramebuffer, GL_COLOR_ATTACHMENT0, m_GBAAEdges.Texture, 0);
            glNamedFramebufferTexture(m_GeometryFramebuffer, GL_DEPTH_STENCIL_ATTACHMENT, depth, 0);
            if (glCheckNamedFramebufferStatus(m_GeometryFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                return;
            glBindFramebuffer(GL_FRAMEBUFFER, m_GeometryFramebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            const float none[4] = { 9.0f, 9.0f, 0.0f, 0.0f };   // no edge info
            glClearBufferfv(GL_COLOR, 0, none);
            Renderer3D::RenderGeometry(this, Renderer3D::GeometryPass::GBAAEdges, viewProj, size);
            m_GeometryReady = true;
        }
        else if (m_AAMode == AntiAliasingMode::SRAA)
        {
            if (m_SRAAWidth != m_Width || m_SRAAHeight != m_Height || !m_SRAAFramebuffer)
            {
                DestroySRAATargets();
                glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &m_SRAANormalMS);
                glTextureStorage2DMultisample(m_SRAANormalMS, 4, GL_RG16F, (GLsizei)m_Width, (GLsizei)m_Height, GL_TRUE);
                glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &m_SRAADepthMS);
                glTextureStorage2DMultisample(m_SRAADepthMS, 4, GL_DEPTH_COMPONENT32F, (GLsizei)m_Width, (GLsizei)m_Height, GL_TRUE);
                glCreateFramebuffers(1, &m_SRAAFramebuffer);
                SceneDepth::Mark(m_SRAAFramebuffer);
                glNamedFramebufferTexture(m_SRAAFramebuffer, GL_COLOR_ATTACHMENT0, m_SRAANormalMS, 0);
                glNamedFramebufferTexture(m_SRAAFramebuffer, GL_DEPTH_ATTACHMENT, m_SRAADepthMS, 0);
                m_SRAAWidth = m_Width;
                m_SRAAHeight = m_Height;
            }
            if (glCheckNamedFramebufferStatus(m_SRAAFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
                return;
            glBindFramebuffer(GL_FRAMEBUFFER, m_SRAAFramebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            glClearBufferfv(GL_COLOR, 0, zero);
            const float one = 1.0f;
            glClearBufferfv(GL_DEPTH, 0, &one);
            Renderer3D::RenderGeometry(this, Renderer3D::GeometryPass::SRAANormalDepth, viewProj, size);
            m_GeometryReady = true;
        }
    }

    bool PostProcessStack::CanDrawReactive()
    {
        const PostProcessStack* st = s_Current;
        return st && (st->m_JitterActive || st->m_StabilityActive) && st->m_SceneFramebuffer && st->m_Samples <= 1;
    }

    namespace
    {
        GLint s_ReactivePrevFramebuffer = 0;   // the scene target bound before the reactive mask draw (EQAA / CSAA: the one with coverage samples)
    }

    uint32_t PostProcessStack::BeginReactiveDraw()
    {
        PostProcessStack* st = s_Current;
        if (!st || !(st->m_JitterActive || st->m_StabilityActive) || !st->m_SceneFramebuffer)
            return 0;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        if (!st->IsSceneDrawTarget((uint32_t)drawFBO))
            return 0;
        // A multisampled scene (MSAA / EQAA / CSAA / TXAA): its depth cannot be bound to a single-sample mask, so the mask is
        // written without a depth test (in this mode the frame TAA sees is already smoothed by the multiple samples; the history
        // is kept in the pixel of a particle behind too). The mask used to not be written at all, and smoke / sparks / dust were
        // reported with a screen rectangle: when firing over a cube the inside of the rectangle was left without history and its
        // edges showed as a box with thin lines
        const bool multisampled = st->m_Samples > 1 || st->m_CoverageSamples > 0;
        st->EnsureTarget(st->m_Reactive, st->m_Width, st->m_Height, GL_R8);
        if (!st->m_ReactiveFramebuffer)
        {
            glCreateFramebuffers(1, &st->m_ReactiveFramebuffer);
            SceneDepth::Mark(st->m_ReactiveFramebuffer);
        }
        // The attachments every time: when the size changes the textures are recreated (the late draw uses the depth + stencil
        // attachment: both are detached first)
        glNamedFramebufferTexture(st->m_ReactiveFramebuffer, GL_COLOR_ATTACHMENT0, st->m_Reactive.Texture, 0);
        glNamedFramebufferTexture(st->m_ReactiveFramebuffer, GL_DEPTH_STENCIL_ATTACHMENT, 0, 0);
        glNamedFramebufferTexture(st->m_ReactiveFramebuffer, GL_DEPTH_ATTACHMENT, multisampled ? 0 : st->m_SceneFramebuffer->GetDepthAttachmentRendererID(), 0);
        if (glCheckNamedFramebufferStatus(st->m_ReactiveFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            return 0;
        s_ReactivePrevFramebuffer = drawFBO;
        glBindFramebuffer(GL_FRAMEBUFFER, st->m_ReactiveFramebuffer);
        if (!st->m_ReactiveUsed)
        {
            const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            glClearBufferfv(GL_COLOR, 0, zero);
            st->m_ReactiveUsed = true;
        }
        return st->m_ReactiveFramebuffer;
    }

    void PostProcessStack::EndReactiveDraw()
    {
        if (s_ReactivePrevFramebuffer)
            glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)s_ReactivePrevFramebuffer);
        else if (s_Current && s_Current->m_SceneFramebuffer)
            glBindFramebuffer(GL_FRAMEBUFFER, s_Current->m_TileFramebuffer ? s_Current->m_TileFramebuffer : s_Current->m_SceneFramebuffer->GetRendererID());
        s_ReactivePrevFramebuffer = 0;
    }

    namespace
    {
        // A copy of a whole single-level texture of the same size and format class (no framebuffer binding changes)
        void CopyWholeTexture(uint32_t src, uint32_t dst, uint32_t width, uint32_t height)
        {
            glCopyImageSubData(src, GL_TEXTURE_2D, 0, 0, 0, 0, dst, GL_TEXTURE_2D, 0, 0, 0, 0, (GLsizei)width, (GLsizei)height, 1);
        }
    }

    void PostProcessStack::BeginParticleTranslucency()
    {
        PostProcessStack* st = s_Current;
        if (!st || !st->m_SceneFramebuffer)
            return;
        st->m_TranslucencyArmed = false;
        // Only the native TAA resolve of a single-sample jittered scene (the copies were made in BeginScene at the scene's size); the scene
        // target must be the one being drawn (another view's stack may still be current)
        if (!st->m_WantSeparateTranslucency || !st->m_JitterActive || st->m_HoldTemporalHistory || st->m_Samples > 1 || st->m_CoverageSamples > 0
            || st->m_TranslucencyCaptured)
            return;
        const auto fits = [st](const RenderTarget& rt) { return rt.Texture && rt.Width == st->m_Width && rt.Height == st->m_Height; };
        if (!fits(st->m_TranslucencyBefore) || !fits(st->m_TranslucencyAfter) || !fits(st->m_ReactiveBeforeParticles) || !fits(st->m_Reactive)
            || !fits(st->m_ParticleTransmittance))
            return;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        if ((uint32_t)drawFBO != st->m_SceneFramebuffer->GetRendererID())
            return;
        st->m_TranslucencyArmed = true;
    }

    void PostProcessStack::NoteTranslucentDraw()
    {
        PostProcessStack* st = s_Current;
        if (!st || !st->m_TranslucencyArmed || st->m_TranslucencyCaptured)
            return;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        if ((uint32_t)drawFBO != st->m_SceneFramebuffer->GetRendererID())
            return;
        // The scene colour without any particle (the first particle colour draw follows) and the mask's coverage so far (water / moving
        // transparent meshes, drawn before the particles)
        CopyWholeTexture(st->m_SceneFramebuffer->GetColorAttachmentRendererID(), st->m_TranslucencyBefore.Texture, st->m_Width, st->m_Height);
        st->m_ReactiveBeforeUsed = st->m_ReactiveUsed;
        if (st->m_ReactiveUsed)
            CopyWholeTexture(st->m_Reactive.Texture, st->m_ReactiveBeforeParticles.Texture, st->m_Width, st->m_Height);
        const float one[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
        glClearTexImage(st->m_ParticleTransmittance.Texture, 0, GL_RGBA, GL_FLOAT, one);
        st->m_TranslucencyCaptured = true;
    }

    uint32_t PostProcessStack::BeginTransmittanceDraw()
    {
        PostProcessStack* st = s_Current;
        if (!st || !st->m_TranslucencyArmed || !st->m_TranslucencyCaptured)
            return 0;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        if ((uint32_t)drawFBO != st->m_SceneFramebuffer->GetRendererID())
            return 0;
        if (!st->m_TransmittanceFramebuffer)
        {
            glCreateFramebuffers(1, &st->m_TransmittanceFramebuffer);
            SceneDepth::Mark(st->m_TransmittanceFramebuffer);
        }
        glNamedFramebufferTexture(st->m_TransmittanceFramebuffer, GL_COLOR_ATTACHMENT0, st->m_ParticleTransmittance.Texture, 0);
        glNamedFramebufferTexture(st->m_TransmittanceFramebuffer, GL_DEPTH_STENCIL_ATTACHMENT, 0, 0);
        glNamedFramebufferTexture(st->m_TransmittanceFramebuffer, GL_DEPTH_ATTACHMENT, st->m_SceneFramebuffer->GetDepthAttachmentRendererID(), 0);
        if (glCheckNamedFramebufferStatus(st->m_TransmittanceFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            return 0;
        glBindFramebuffer(GL_FRAMEBUFFER, st->m_TransmittanceFramebuffer);
        return st->m_TransmittanceFramebuffer;
    }

    void PostProcessStack::EndTransmittanceDraw()
    {
        if (s_Current && s_Current->m_SceneFramebuffer)
            glBindFramebuffer(GL_FRAMEBUFFER, s_Current->m_TileFramebuffer ? s_Current->m_TileFramebuffer : s_Current->m_SceneFramebuffer->GetRendererID());
    }

    void PostProcessStack::EndParticleTranslucency()
    {
        PostProcessStack* st = s_Current;
        if (!st || !st->m_TranslucencyArmed)
            return;
        st->m_TranslucencyArmed = false;
        if (!st->m_TranslucencyCaptured)
            return;
        CopyWholeTexture(st->m_SceneFramebuffer->GetColorAttachmentRendererID(), st->m_TranslucencyAfter.Texture, st->m_Width, st->m_Height);
        st->m_TranslucencyDone = true;
    }

    uint32_t PostProcessStack::GetCurrentSamples()
    {
        if (!s_Current)
            return 1u;
        // 321: with EQAA / CSAA the scene target is single-sample but the scene is drawn into a framebuffer with coverage samples; the
        // depth test is done at those samples' positions and the resolved depth comes from one sample. It used to return 1: the Viewport
        // grid assumed the depth was at the pixel centre and gave no slope margin, the ground's samples stayed in front of the grid at low
        // angles, and the grid and axis lines on the ground never showed with EQAA (only the parts in front of the sky)
        const uint32_t coverage = (s_Current->m_CoverageFramebuffer && s_Current->m_CoverageSamples > 0) ? s_Current->m_CoverageSamples : 0u;
        return std::max({ 1u, s_Current->m_Samples, s_Current->m_TileSamples, coverage });
    }

    uint32_t PostProcessStack::GetCurrentSceneDepth()
    {
        if (!s_Current || !s_Current->m_SceneFramebuffer || s_Current->m_Samples > 1 || s_Current->m_TileSamples > 1)
            return 0;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        if ((uint32_t)drawFBO != s_Current->m_SceneFramebuffer->GetRendererID())
            return 0;
        const uint32_t depth = s_Current->m_SceneFramebuffer->GetDepthAttachmentRendererID();
        // OpenGL ES / WebGL 2 (and desktop 3.3 - 4.4 without the extension) have no glTextureBarrier: a texture may not be read while it is bound as a target, not even with depth writes off (a
        // browser drops the draw, on a phone the newest depth is still in the tile memory). The shader reads a copy, made once per view: everything
        // that asks for the depth (water, particles) is drawn after the opaque geometry and writes none
        if (Renderer::GetAPI() != RendererAPI::API::OpenGL || GLProfile::Current().TextureBarrier)
            return depth;
        PostProcessStack& st = *s_Current;
        if (!st.m_SceneDepthCopied)
        {
            if (!st.m_SceneDepthCopy || st.m_SceneDepthCopy->GetSpecification().Width != st.m_Width || st.m_SceneDepthCopy->GetSpecification().Height != st.m_Height)
            {
                FramebufferSpecification spec;
                spec.Width = st.m_Width;
                spec.Height = st.m_Height;
                spec.Attachments = { FramebufferTextureFormat::SceneDepth };   // the scene target's format: a depth blit needs the same one
                st.m_SceneDepthCopy = Framebuffer::Create(spec);
                glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)drawFBO);
            }
            glBlitNamedFramebuffer((GLuint)drawFBO, st.m_SceneDepthCopy->GetRendererID(), 0, 0, (GLint)st.m_Width, (GLint)st.m_Height, 0, 0, (GLint)st.m_Width,
                                   (GLint)st.m_Height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
            st.m_SceneDepthCopied = true;
        }
        return st.m_SceneDepthCopy->GetDepthAttachmentRendererID();
    }

    uint32_t PostProcessStack::GetSceneShadowMaskTexture() const
    {
        if (!m_HasShadowMask)
            return 0;
        if (m_ResolvedFramebuffer)
            return m_ResolvedFramebuffer->GetColorAttachmentRendererID(3);
        return m_SceneFramebuffer ? m_SceneFramebuffer->GetColorAttachmentRendererID(3) : 0;
    }

    uint32_t PostProcessStack::GetSceneIndirectTexture() const
    {
        if (!m_HasIndirect)
            return 0;
        if (m_ResolvedFramebuffer)
            return m_ResolvedFramebuffer->GetColorAttachmentRendererID(4);
        return m_SceneFramebuffer ? m_SceneFramebuffer->GetColorAttachmentRendererID(4) : 0;
    }

    void PostProcessStack::PrepareCurrentScene()
    {
        if (!s_Current || !s_Current->m_HasIndirect || !s_Current->m_IndirectClearPending || !s_Current->m_SceneFramebuffer)
            return;
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        const GLuint scene = (s_Current->m_CoverageFramebuffer && s_Current->m_CoverageSamples > 0) ? s_Current->m_CoverageFramebuffer
                                                                                                      : s_Current->m_SceneFramebuffer->GetRendererID();
        if ((GLuint)drawFBO != scene)
            return;
        s_Current->m_IndirectClearPending = false;
        const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        glClearBufferfv(GL_COLOR, 4, zero);
    }

    uint32_t PostProcessStack::GetSceneNormalTexture() const
    {
        if (!m_HasNormals)
            return 0;
        if (m_Samples > 1 && m_ResolvedFramebuffer)
            return m_ResolvedFramebuffer->GetColorAttachmentRendererID(1);
        return m_SceneFramebuffer ? m_SceneFramebuffer->GetColorAttachmentRendererID(1) : 0;
    }

    uint32_t PostProcessStack::GetSceneAlbedoTexture() const
    {
        if (!m_HasAlbedo)
            return 0;
        if (m_Samples > 1 && m_ResolvedFramebuffer)
            return m_ResolvedFramebuffer->GetColorAttachmentRendererID(2);
        return m_SceneFramebuffer ? m_SceneFramebuffer->GetColorAttachmentRendererID(2) : 0;
    }

    namespace
    {
        int s_RebuildSyncSetting = -1;   // -1: by the driver (below), 0 / 1: r.RebuildSync
        // The rebuild race is Mesa's (radeonsi on Polaris, the depth buffer's HTILE after new targets are first used: none with
        // AMD_DEBUG=nohyperz, unchanged with nooutoforder). Every driver keeps the wait. Liste 1 item 8: an earlier bisect of Mesa's source
        // took commit 88986dcc9 "radeonsi: account for outputs_written when updating spi_shader_col_format" (Mesa 26.1) for the fix and
        // dropped the wait from 26.1 on, but with that commit native TAA's outputs after its empty draw buffer were lost and the image froze
        // while TAA was on: the glitch frames were hidden, not gone. With the draw buffers fixed (no empty slot) the same build shows the
        // glitch again without the wait (zz_fbcur with r.RebuildSync 0: 8 / 4 / 6 glitch frames in three runs, the system's Mesa 25.3.6
        // 2 / 4 / 4, AMD_DEBUG=nohyperz 0 / 0 / 0)
        bool DriverNeedsRebuildSync()
        {
            return true;
        }
    }
    // 390's flush stays on every driver unless r.RebuildSync 0: with Mesa 27 (main of 11 December 2026) the Play warm-up test still broke
    // without it in 2 of 3 runs, while the rebuild race (aa_switch_rebuild_glitch) was gone in 3 of 3 runs
    bool PostProcessStack::FlushBeforeRedraw() { return s_RebuildSyncSetting != 0; }
    void PostProcessStack::SetRebuildSync(bool on) { s_RebuildSyncSetting = on ? 1 : 0; }
    bool PostProcessStack::GetRebuildSync() { return s_RebuildSyncSetting >= 0 ? s_RebuildSyncSetting == 1 : DriverNeedsRebuildSync(); }

    void PostProcessStack::EndScene()
    {
        PassSplit::End();
        ++m_PoolClock;
        if (!m_TargetPool.empty() || !m_ScenePool.empty() || !m_CoveragePool.empty())
            TrimTargetPools(false);
        // In the 3 frames after the scene targets are rebuilt, wait for the GPU to finish after the scene is drawn. In these frames
        // AMD Polaris (radeonsi, Mesa 25.3) did not draw some objects in screen tiles (a 16 px checkerboard) or in bands: when the
        // targets were rebuilt by TAA <-> FSAA, the window size or Stop, the middle row of the cubes and the stairs were missing and
        // the wall behind showed (in 36 of 37 runs of a test switching the AA 20 times, 1-3 times per run). The GL commands sent in
        // broken and good frames are identical; it never comes up on the Vulkan back end or with Hyper-Z off (AMD_DEBUG=nohyperz): a
        // timing race in the driver after new textures are first used on the GPU. Waiting right after the rebuild (before drawing)
        // does not prevent it at all, and waiting only on the first frame is not enough (4 of 5 runs broken); waiting in the first 3
        // frames prevents it completely. It runs only in frames where a target was rebuilt and on a real OpenGL driver (the
        // translation layers need none): the speed of ordinary frames, Hyper-Z and the image do not change
        if (m_OpaqueSyncFrames > 0)
            --m_OpaqueSyncFrames;
        if (m_SyncAfterRebuild > 0)
        {
            --m_SyncAfterRebuild;
            if (RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL && GetRebuildSync())
            {
                CQ_PROFILE_SAMPLE("Render.RebuildSync", Rendering);
                glFinish();
            }
        }
        if (m_SampleShading)
        {
            glDisable(GL_SAMPLE_SHADING);
            m_SampleShading = false;
        }
        if (m_Direct)
        {
            EndDirectScene();
            return;
        }
        if (m_CoverageFramebuffer && m_CoverageSamples > 0)
        {
            // The EQAA / CSAA resolve: from the renderbuffers with coverage samples into the scene
            // target's (single-sample) attachments
            const GLuint src = m_CoverageFramebuffer, dst = m_SceneFramebuffer->GetRendererID();
            const int count = 1 + (m_HasNormals ? 1 : 0) + (m_HasAlbedo ? 1 : 0) + (m_HasShadowMask ? 1 : 0) + (m_HasIndirect ? 1 : 0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            for (int a = 0; a < count; ++a)
            {
                glNamedFramebufferReadBuffer(src, GL_COLOR_ATTACHMENT0 + a);
                glNamedFramebufferDrawBuffer(dst, GL_COLOR_ATTACHMENT0 + a);
                glBlitNamedFramebuffer(src, dst, 0, 0, m_Width, m_Height, 0, 0, m_Width, m_Height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            }
            glBlitNamedFramebuffer(src, dst, 0, 0, m_Width, m_Height, 0, 0, m_Width, m_Height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
            glNamedFramebufferReadBuffer(src, GL_COLOR_ATTACHMENT0);
            const GLenum all[5] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3, GL_COLOR_ATTACHMENT4 };
            glNamedFramebufferDrawBuffers(dst, count, all);
            return;
        }
        m_SceneFramebuffer->Unbind();
        if (m_Samples > 1 && m_ResolvedFramebuffer)
        {
            glBindFramebuffer(GL_READ_FRAMEBUFFER, m_SceneFramebuffer->GetRendererID());
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_ResolvedFramebuffer->GetRendererID());
            // Colour: a tone-mapping weighted resolve (the hardware mean without a shader)
            ResolveMultisampleColor();
            glBindFramebuffer(GL_READ_FRAMEBUFFER, m_SceneFramebuffer->GetRendererID());
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_ResolvedFramebuffer->GetRendererID());
            glBlitFramebuffer(0, 0, m_Width, m_Height, 0, 0, m_Width, m_Height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
            if (m_HasNormals)
            {
                // The SSR / SSGI attachments are resolved too (nearest sample)
                const GLuint src = m_SceneFramebuffer->GetRendererID(), dst = m_ResolvedFramebuffer->GetRendererID();
                const int extra = m_HasIndirect ? 4 : (m_HasShadowMask ? 3 : (m_HasAlbedo ? 2 : 1));
                for (int a = 1; a <= extra; ++a)
                {
                    glNamedFramebufferReadBuffer(src, GL_COLOR_ATTACHMENT0 + a);
                    glNamedFramebufferDrawBuffer(dst, GL_COLOR_ATTACHMENT0 + a);
                    glBlitNamedFramebuffer(src, dst, 0, 0, m_Width, m_Height, 0, 0, m_Width, m_Height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                }
                glNamedFramebufferReadBuffer(src, GL_COLOR_ATTACHMENT0);
                const GLenum all[5] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3, GL_COLOR_ATTACHMENT4 };
                glNamedFramebufferDrawBuffers(dst, extra + 1, all);
            }
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
        }
    }

    // ---- Post.HDR off: the scene goes straight into the display's colours ------------------------------------------------------------------

    bool PostProcessStack::IsCurrentDirect()
    {
        if (!s_Current || !s_Current->m_Direct || !s_Current->m_SceneFramebuffer)
            return false;
        // A probe, a mirror or a camera of its own drawn in between has another target, in linear HDR
        GLint drawFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFBO);
        return s_Current->IsSceneDrawTarget((uint32_t)drawFBO);
    }

    glm::vec3 PostProcessStack::SceneClearColor(const glm::vec3& linear) const
    {
        if (!m_Direct)
            return linear;
        // The background keeps its colour with the Neutral tone mapper up to 0.76 (its floor is only for geometry); the others move it as in Include/Tonemap.glsl
        glm::vec3 c = glm::max(linear, glm::vec3(0.0f)) * m_DisplayExposure;
        const float luminance = glm::dot(c, glm::vec3(0.2126f, 0.7152f, 0.0722f));
        const float peak = std::max({ c.r, c.g, c.b });
        if (m_DisplayTonemapper == (int)Tonemapper::Neutral && peak >= 0.76f)
        {
            const float newPeak = 1.0f - 0.24f * 0.24f / (peak + 0.24f - 0.76f);
            c = glm::mix(c * (newPeak / peak), glm::vec3(newPeak), 1.0f - 1.0f / (0.15f * (peak - newPeak) + 1.0f));
        }
        else if (m_DisplayTonemapper == (int)Tonemapper::ACES)
        {
            const glm::mat3 in(0.59719f, 0.07600f, 0.02840f, 0.35458f, 0.90834f, 0.13383f, 0.04823f, 0.01566f, 0.83777f);
            const glm::mat3 out(1.60475f, -0.10208f, -0.00327f, -0.53108f, 1.10813f, -0.07276f, -0.07367f, -0.00605f, 1.07602f);
            c = in * c;
            c = out * ((c * (c + 0.0245786f) - 0.000090537f) / (c * (0.983729f * c + 0.4329510f) + 0.238081f));
        }
        else if (m_DisplayTonemapper == (int)Tonemapper::AgX)
        {
            const glm::mat3 in(0.842479062253094f, 0.0423282422610123f, 0.0423756549057051f, 0.0784335999999992f, 0.878468636469772f, 0.0784336f, 0.0792237451477643f,
                               0.0791661274605434f, 0.879142973793104f);
            const glm::mat3 out(1.19687900512017f, -0.0528968517574562f, -0.0529716355144438f, -0.0980208811401368f, 1.15190312990417f, -0.0980434501171241f,
                                -0.0990297440797205f, -0.0989611768448433f, 1.15107367264116f);
            c = glm::clamp((glm::log2(in * glm::max(c, glm::vec3(1e-10f))) + 12.47393f) / (4.026069f + 12.47393f), 0.0f, 1.0f);
            const glm::vec3 x2 = c * c, x4 = x2 * x2;
            c = out * (15.5f * x4 * x2 - 40.14f * x4 * c + 31.96f * x4 - 6.868f * x2 * c + 0.4298f * x2 + 0.1191f * c - 0.00232f);
            return glm::clamp(c, 0.0f, 1.0f);   // already as the display shows it
        }
        else if (m_DisplayTonemapper == (int)Tonemapper::Reinhard)
            c /= 1.0f + luminance;
        return Math::LinearToSRGB(glm::clamp(c, 0.0f, 1.0f));
    }

    void PostProcessStack::BindSceneTarget()
    {
        if (!m_TileFramebuffer)
        {
            m_SceneFramebuffer->Bind();
            return;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, m_TileFramebuffer);
        glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
    }

    // The edges are smoothed in the tile memory of a phone's GPU: neither the samples nor the depth are ever written to the main memory
    bool PostProcessStack::CreateTileFramebuffer(uint32_t samples)
    {
        glGenRenderbuffers(1, &m_TileDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, m_TileDepth);
        GLProfile::TileRenderbufferStorage((int)samples, SceneDepth::Format(), (int)m_Width, (int)m_Height);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        glGenFramebuffers(1, &m_TileFramebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, m_TileFramebuffer);
        GLProfile::FramebufferTexture2DMultisample(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, m_SceneFramebuffer->GetColorAttachmentRendererID(), (int)samples);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_TileDepth);
        const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        if (complete)
            SceneDepth::Mark(m_TileFramebuffer);
        else
            DestroyTileFramebuffer();
        return complete;
    }

    void PostProcessStack::DestroyTileFramebuffer()
    {
        if (m_TileFramebuffer)
        {
            SceneDepth::Unmark(m_TileFramebuffer);
            glDeleteFramebuffers(1, &m_TileFramebuffer);
        }
        if (m_TileDepth)
            glDeleteRenderbuffers(1, &m_TileDepth);
        m_TileFramebuffer = m_TileDepth = 0;
    }

    void PostProcessStack::EndDirectScene()
    {
        const GLenum depth = GL_DEPTH_STENCIL_ATTACHMENT;
        if (m_TileFramebuffer)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, m_TileFramebuffer);
            glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &depth);
        }
        else if (m_Samples > 1 && m_ResolvedFramebuffer)
        {
            // The colours are the display's already: the plain mean of the samples
            const GLuint src = m_SceneFramebuffer->GetRendererID(), dst = m_ResolvedFramebuffer->GetRendererID();
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBlitNamedFramebuffer(src, dst, 0, 0, (GLint)m_Width, (GLint)m_Height, 0, 0, (GLint)m_Width, (GLint)m_Height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            if (m_KeepSceneDepth)
                glBlitNamedFramebuffer(src, dst, 0, 0, (GLint)m_Width, (GLint)m_Height, 0, 0, (GLint)m_Width, (GLint)m_Height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
            const GLenum both[2] = { GL_COLOR_ATTACHMENT0, GL_DEPTH_STENCIL_ATTACHMENT };
            glBindFramebuffer(GL_FRAMEBUFFER, src);
            glInvalidateFramebuffer(GL_FRAMEBUFFER, 2, both);
        }
        else if (!m_KeepSceneDepth)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, m_SceneFramebuffer->GetRendererID());
            glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &depth);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void PostProcessStack::SetDirectWishes(const PostProcessSettings& settings, bool litScene)
    {
        m_WantDirect = true;
        m_WantTAA = m_WantTXAA = m_WantMultisampleTAA = m_WantSampleShading = m_WantStability = m_WantFogDelta = m_WantDetailLodBias = false;
        m_WantSeparateTranslucency = m_WantSeparateTranslucencyLDR = false;
        m_WantNormals = m_WantAlbedo = m_WantIndirect = m_WantGeometry = false;
        m_WantTAAVariant = 0;
        m_WantCoverageSamples = 0;
        m_WantRenderScale = 1.0f;
        // MSAA is the one method that works without the finished HDR image; the others become 4x (in a pure 2D scene there are no edges to smooth)
        const AntiAliasingMode wanted = AntiAliasing::GetPlan(settings).AA;
        if (m_PointUpscale || wanted == AntiAliasingMode::None)
            m_WantSamples = 1;
        else if (wanted == AntiAliasingMode::MSAA)
            m_WantSamples = (uint32_t)std::clamp(settings.MSAASamples, 2, 8);
        else
            m_WantSamples = litScene ? 4 : 1;
    }

    void PostProcessStack::ResolveMultisampleColor()
    {
        auto shader = PostProcess::GetShader("MSAAResolve");
        const GLuint src = m_SceneFramebuffer->GetRendererID(), dst = m_ResolvedFramebuffer->GetRendererID();
        if (!Valid(shader))
        {
            glBlitNamedFramebuffer(src, dst, 0, 0, m_Width, m_Height, 0, 0, m_Width, m_Height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            return;
        }
        if (m_SamplePositionsFor != m_Samples)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, src);
            for (uint32_t i = 0; i < m_Samples && i < 16; ++i)
                glGetMultisamplefv(GL_SAMPLE_POSITION, i, &m_SamplePositions[2 * i]);
            m_SamplePositionsFor = m_Samples;
        }
        const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE);
        GLboolean depthMask = GL_TRUE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glDepthMask(GL_FALSE);
        glBindFramebuffer(GL_FRAMEBUFFER, dst);
        glNamedFramebufferDrawBuffer(dst, GL_COLOR_ATTACHMENT0);
        glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
        shader->Bind();
        shader->SetInt("u_Color", 0);
        shader->SetInt("u_Samples", (int)std::min<uint32_t>(m_Samples, 16));
        shader->SetInt("u_Wide", m_TXAA ? 1 : 0);
        for (uint32_t i = 0; i < m_Samples && i < 16; ++i)
            shader->SetFloat2("u_SamplePos[" + std::to_string(i) + "]", glm::vec2(m_SamplePositions[2 * i], m_SamplePositions[2 * i + 1]));
        glBindTextureUnit(0, m_SceneFramebuffer->GetColorAttachmentRendererID(0));
        PostProcess::DrawFullscreenQuad();
        glBindTextureUnit(0, 0);
        if (depthTest) glEnable(GL_DEPTH_TEST);
        if (blend) glEnable(GL_BLEND);
        if (cull) glEnable(GL_CULL_FACE);
        glDepthMask(depthMask);
        Renderer::GetStats().PostProcessPasses++;
    }

    namespace
    {
        // The methods using temporal accumulation (the TAA pass)
        bool UsesTemporalAA(AntiAliasingMode aa)
        {
            switch (aa)
            {
                case AntiAliasingMode::TAA:
                case AntiAliasingMode::TAA_FXAA:
                case AntiAliasingMode::TXAA:
                case AntiAliasingMode::TSAA:
                case AntiAliasingMode::TSSAA:
                    return true;
                default:
                    return false;
            }
        }

        // Does the HDR TAA resolve run in this mode: the temporal methods, and with "Temporal Stability" on all single-frame methods
        // (FXAA, SMAA, MLAA, CMAA, DEAA, GBAA, SRAA; the MSAA, EQAA, RGSS, SGSSAA, SSAA family enter TAA with their own multisampled
        // result, and the wall top staircase is closed by the accumulation too). With these methods looking at a single frame, detail
        // thinner than a pixel (the gaps between cubes, a distant step) coincided with a sample point one moment and not the next as
        // the camera slid, and blinked while walking; averaging with the previous frames did not fully stop the blinking and also
        // opened the gaps. A subpixel jitter + accumulation samples the detail from a different point of the pixel every frame (TAA);
        // the method is applied only on pixels without a TAA history (newly disoccluded)
        bool UsesTAAResolve(AntiAliasingMode aa, const PostProcessSettings& settings)
        {
            // SMAA T2x: with Temporal Stability on it enters the TAA resolve (SMAA + accumulation); with it off its own
            // two-frame resolve
            return UsesTemporalAA(aa) || (settings.TemporalStability && AntiAliasing::HasTemporalStability() && (AntiAliasing::IsSingleFrame(aa) || aa == AntiAliasingMode::SMAA_T2X));
        }

        uint32_t FloatBits(float f)
        {
            uint32_t u = 0;
            std::memcpy(&u, &f, sizeof(u));
            return u;
        }

        void SetUInt4(const std::shared_ptr<Shader>& shader, const char* name, const glm::uvec4& v)
        {
            const GLuint program = shader->GetRendererID();
            const GLint loc = glGetUniformLocation(program, name);
            if (loc >= 0)
                glProgramUniform4ui(program, loc, v.x, v.y, v.z, v.w);
        }
    }

    uint32_t PostProcessStack::RunEdgeMask(uint32_t w, uint32_t h)
    {
        // 330: the geometric edge mask where the sharpening is undone; blended with the previous frame's mask while the camera is still
        // (EdgeMask.cqsh)
        auto mask = PostProcess::GetShader("EdgeMask");
        if (!Valid(mask))
            return 0;
        const uint32_t normals = GetSceneNormalTexture();
        const uint32_t depth = GetSceneDepthTexture();
        // Liste 1 item 9: the tests between neighbouring internal samples once per frame at the internal resolution (EdgePairs.cqsh); the
        // mask reads them instead of repeating them for every output pixel (the same values: 2.86 -> 0.73 ms with TAA + NIS maximized
        // at 1080p while moving)
        auto pairsShader = PostProcess::GetShader("EdgePairs");
        GLint depthW = 0, depthH = 0;
        if (depth)
        {
            glGetTextureLevelParameteriv(depth, 0, GL_TEXTURE_WIDTH, &depthW);
            glGetTextureLevelParameteriv(depth, 0, GL_TEXTURE_HEIGHT, &depthH);
        }
        if (!Valid(pairsShader) || depthW <= 0 || depthH <= 0)
            return 0;
        {
            CQ_PROFILE_GPU("Edge Pairs");
            EnsureTarget(m_EdgePairs, (uint32_t)depthW, (uint32_t)depthH, GL_RGBA32F);
            EnsureTarget(m_EdgeAny, (uint32_t)depthW, (uint32_t)depthH, GL_R8);
            glNamedFramebufferTexture(m_EdgePairs.Framebuffer, GL_COLOR_ATTACHMENT1, m_EdgeAny.Texture, 0);
            const GLenum pairBuffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
            glNamedFramebufferDrawBuffers(m_EdgePairs.Framebuffer, 2, pairBuffers);
            glBindFramebuffer(GL_FRAMEBUFFER, m_EdgePairs.Framebuffer);
            glViewport(0, 0, depthW, depthH);
            pairsShader->Bind();
            pairsShader->SetInt("u_EdgeDepth", 0);
            pairsShader->SetInt("u_EdgeNormal", 1);
            pairsShader->SetInt("u_HasEdgeNormal", normals ? 1 : 0);
            pairsShader->SetFloat2("u_EdgeNearFar", glm::vec2(m_FinalNear, m_FinalFar));
            BindTexture(0, depth);
            BindTexture(1, normals);
            PostProcess::DrawFullscreenQuad();
            glNamedFramebufferDrawBuffers(m_EdgePairs.Framebuffer, 1, pairBuffers);
            glNamedFramebufferTexture(m_EdgePairs.Framebuffer, GL_COLOR_ATTACHMENT1, 0, 0);
            Renderer::GetStats().PostProcessPasses++;
        }
        const int next = 1 - m_EdgeMaskIndex;
        EnsureTarget(m_EdgeMask[0], w, h, GL_RG8);
        EnsureTarget(m_EdgeMask[1], w, h, GL_RG8);
        glBindFramebuffer(GL_FRAMEBUFFER, m_EdgeMask[next].Framebuffer);
        glViewport(0, 0, (GLsizei)w, (GLsizei)h);
        mask->Bind();
        mask->SetInt("u_EdgePairs", 0);
        mask->SetInt("u_EdgeAny", 1);
        mask->SetInt("u_PrevMask", 2);
        mask->SetFloat2("u_EdgeJitterUV", m_JitterNDC * 0.5f);
        const bool useHistory = m_EdgeMaskValid && m_CameraStill && m_EdgeMask[m_EdgeMaskIndex].Width == w && m_EdgeMask[m_EdgeMaskIndex].Height == h;
        mask->SetInt("u_UseHistory", useHistory ? 1 : 0);
        mask->SetFloat("u_HistoryWeight", 0.9f);
        BindTexture(0, m_EdgePairs.Texture);
        BindTexture(1, m_EdgeAny.Texture);
        BindTexture(2, m_EdgeMask[m_EdgeMaskIndex].Texture);
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses++;
        m_EdgeMaskIndex = next;
        m_EdgeMaskValid = true;
        return m_EdgeMask[next].Texture;
    }

    // Where the vignette begins and where it is complete, in picture heights from the middle (the same sums as Composite.cqsh)
    static glm::vec2 VignetteRange(const PostProcessSettings& settings)
    {
        const float inner = 0.95f + (0.15f - 0.95f) * std::clamp(settings.VignetteIntensity, 0.0f, 1.0f);
        return glm::vec2(inner, inner + std::max(settings.VignetteSmoothness, 0.01f));
    }

    // How much of the sharpener's change of weak detail stays after TAAU (Sharpen.cqsh; x the camera still, y walking). NIS draws it too softly, CAS
    // sharpens it more than SSAA shows it. Mean error against SSAA in the FPS template, still / walking (levels):
    // FSR 1 with NIS's shares 0.700 / 1.399, with its own 0.699 / 1.330; CAS 0.798 / 1.564 -> 0.720 / 1.405; TSR 0.674 / 1.397 -> 0.675 / 1.328
    // CAS standing: 0.5 was right for the coarser textures surfaces had before (1.08 of SSAA's sharpness with it, now 1.01)
    // z: how much of the whole change stays on a pixel that has not settled and is not made of raw samples: standing, CAS on the finer textures was 0.780 levels off SSAA (0.760 on the
    // coarser ones), with 0.85 of it 0.753
    static glm::vec3 SharpenerShare(UpscalerMode sharpener)
    {
        switch (sharpener)
        {
            case UpscalerMode::NIS: return { 1.15f, 1.85f, 1.0f };
            case UpscalerMode::CAS: return { 0.2f, 0.7f, 0.85f };
            default:                return { 1.0f, 1.0f, 1.0f };
        }
    }

    // How much of the whole change stays on a pixel made of raw samples (Include/RawFrames.glsl), which has lost little to make up for: with all of it the walking picture was sharper than
    // SSAA's (NIS 1.10, CAS 1.21, FSR 1 1.10) and its lines too dark. x: of a change that makes the pixel darker where the surface keeps its size on the screen (walking sideways), y: where it
    // grows by 4 % a frame or more (running up a ramp): the older samples were taken from farther away there and are coarser than this frame's, thin dark lines lose depth. z: of a change that
    // makes the pixel lighter; w: how much of the change of weak detail goes on a surface that keeps its size (CAS sharpens weak detail and light pixels more than thin dark lines).
    // NIS, thin dark lines against a picture of 16 samples a pixel: up the ramp 0.92 of their depth with y 0.085, 0.98 with 0.5; with 0.85 no deeper, but farther from it everywhere else
    static glm::vec4 RawShare(UpscalerMode sharpener)
    {
        switch (sharpener)
        {
            case UpscalerMode::NIS: return { 0.12f, 0.5f, 0.07f, 0.0f };
            case UpscalerMode::CAS: return { 0.35f, 0.5f, 0.0f, 1.0f };
            default:                return { 0.05f, 0.5f, 0.02f, 0.0f };
        }
    }

    // The same share on a pixel that has settled while the camera stands, also of TAAU's and TSR's own amount: its samples are weighted as SSAA weights its own (TemporalKernel.h), there is
    // little left to make up for (as sharp as SSAA to 3 %; with none of it 0.955 of SSAA's)
    static float SettledShare(UpscalerMode sharpener)
    {
        return sharpener == UpscalerMode::NIS ? 0.1f : 0.25f;
    }

    uint32_t PostProcessStack::RunSpatialSharpener(uint32_t source, uint32_t w, uint32_t h, float sharpness)
    {
        if (m_SpatialSharpener != UpscalerMode::NIS && m_SpatialSharpener != UpscalerMode::FSR1 && m_SpatialSharpener != UpscalerMode::CAS)
            return source;
        EnsureTarget(m_SpatialSharpen, w, h, GL_RGBA8);
        sharpness = std::clamp(sharpness, 0.0f, 1.0f);
        if (m_SpatialSharpener == UpscalerMode::NIS)
        {
            // NVSharpen (NIS's 1:1 mode): a compute shader, the constants in the same buffer as NVScaler's
            auto nis = PostProcess::GetShader("NIS_Sharpen");
            NISConfig config{};
            if (!Valid(nis) || !NVSharpenUpdateConfig(config, sharpness, 0, 0, w, h, w, h, 0, 0, NISHDRMode::None))
                return source;
            EnsureNISResources();
            glNamedBufferSubData(m_NISConstants, 0, sizeof(NISConfig), &config);
            nis->Bind();
            nis->SetInt("in_texture", 0);
            nis->SetInt("out_texture", 0);
            glBindBufferBase(GL_UNIFORM_BUFFER, UniformBinding::PostProcessConstants, m_NISConstants);
            BindTexture(0, source);
            glBindImageTexture(0, m_SpatialSharpen.Texture, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
            glDispatchCompute((w + 31) / 32, (h + 31) / 32, 1);
            glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);
            glBindImageTexture(0, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
            Renderer::GetStats().PostProcessPasses++;
            return m_SpatialSharpen.Texture;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, m_SpatialSharpen.Framebuffer);
        glViewport(0, 0, (GLsizei)w, (GLsizei)h);
        if (m_SpatialSharpener == UpscalerMode::FSR1)
        {
            // The sharpening half of FSR 1 (RCAS): 0 = sharpest .. 2 stops less
            auto rcas = PostProcess::GetShader("FSR_RCAS");
            if (!Valid(rcas))
                return source;
            rcas->Bind();
            rcas->SetInt("u_Source", 0);
            rcas->SetFloat2("u_OutOrigin", glm::vec2(0.0f));
            const float rs = std::exp2(-(1.0f - sharpness) * 2.0f);
            SetUInt4(rcas, "u_Con", glm::uvec4(FloatBits(rs), glm::packHalf2x16(glm::vec2(rs, rs)), 0u, 0u));
        }
        else
        {
            // CAS (without scaling)
            auto cas = PostProcess::GetShader("CAS");
            if (!Valid(cas))
                return source;
            cas->Bind();
            cas->SetInt("u_Source", 0);
            cas->SetFloat2("u_OutOrigin", glm::vec2(0.0f));
            const float sharp = -1.0f / glm::mix(8.0f, 5.0f, sharpness);
            SetUInt4(cas, "u_Const0", glm::uvec4(FloatBits(1.0f), FloatBits(1.0f), FloatBits(0.0f), FloatBits(0.0f)));
            SetUInt4(cas, "u_Const1", glm::uvec4(FloatBits(sharp), glm::packHalf2x16(glm::vec2(sharp, 0.0f)), FloatBits(8.0f), 0u));
        }
        BindTexture(0, source);
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses++;
        return m_SpatialSharpen.Texture;
    }

    void PostProcessStack::ResolveAntiAliasing(const PostProcessSettings& settings, const RenderCamera& camera, bool litScene)
    {
        m_Upscaler = UpscalerMode::None;
        m_SpatialSharpener = UpscalerMode::None;
        m_CASSharpen = false;
        m_CASStrength = 0.0f;
        m_UseFSR2 = false;
        m_UseDLSS = false;
        m_UseXeSS = false;
        m_UseMetalFX = false;
        if (m_PointUpscale)
        {
            m_AAMode = AntiAliasingMode::None;
            return;
        }
        // The upscalers in old scenes' AA lists (FSR, DLSS, CAS ...) become TAA + upscaler / sharpening in the plan
        const AntiAliasing::Plan plan = AntiAliasing::GetPlan(settings);
        // 363: an editor debug view keeps the project's anti-aliasing and upscaler while its effects are off
        const bool aaOn = settings.Enabled || m_DebugViewAA;
        AntiAliasingMode aa = AntiAliasing::ResolveForThisSystem(aaOn ? plan.AA : AntiAliasingMode::FXAA);
        // No temporal method with an orthographic camera (TAA falls to FXAA, TXAA to MSAA)
        if (camera.Orthographic)
        {
            if (aa == AntiAliasingMode::TXAA)
                aa = AntiAliasingMode::MSAA;
            else if (aa == AntiAliasingMode::TAA || aa == AntiAliasingMode::TAA_FXAA || aa == AntiAliasingMode::TSAA || aa == AntiAliasingMode::TSSAA)
                aa = AntiAliasingMode::FXAA;
            else if (aa == AntiAliasingMode::SMAA_T2X || aa == AntiAliasingMode::FSRAA || aa == AntiAliasingMode::DLAA || aa == AntiAliasingMode::XeSSAA)
                aa = AntiAliasingMode::SMAA;   // no jitter: only SMAA 1x
        }
        // A pure 2D scene (sprites only, a plain background): the default FXAA blurs the fine detail inside sprites, and there are no 3D
        // edges to smooth
        if (aa == AntiAliasingMode::FXAA && !litScene)
            aa = AntiAliasingMode::None;
        m_AAMode = aa;
        if (!aaOn)
            return;
        // Supersampling draws at a resolution higher than native: no upscaler is used then
        if (!AntiAliasing::IsSupersampling(aa))
            m_Upscaler = AntiAliasing::ResolveUpscalerForThisSystem(plan.Upscaler);
        // No jitter with an orthographic camera: spatial FSR 1 instead of a temporal upscaler
        if (camera.Orthographic && (IsLDRTemporalUpscaler(m_Upscaler) || m_Upscaler == UpscalerMode::FSR2 || m_Upscaler == UpscalerMode::DLSS ||
                                    m_Upscaler == UpscalerMode::XeSS || m_Upscaler == UpscalerMode::MetalFX))
            m_Upscaler = UpscalerMode::FSR1;
        // If the FSR 2 context could not be set up (shader / driver): the upscaler is FSR 1, TAA
        // instead of FSR AA
        if (m_FSR2 && m_FSR2->HasFailed())
        {
            if (m_Upscaler == UpscalerMode::FSR2)
                m_Upscaler = UpscalerMode::FSR1;
            if (m_AAMode == AntiAliasingMode::FSRAA)
                m_AAMode = AntiAliasingMode::TAA;
        }
        // 310 / 149: temporal AA + a spatial upscaler, as in the other engines (Unreal's default: temporal upscaling on, NVIDIA's NIS plug-in in
        // the secondary upscaler mode; in Unity HDRP / Godot the temporal method does the magnification too): the AA's own temporal upscaler does
        // the magnification (TAA -> TAAU, FSR AA -> FSR 2, DLAA -> DLSS, XeSS AA -> XeSS), and the chosen spatial upscaler only sharpens at the
        // output resolution (NIS -> NVSharpen, FSR 1 -> RCAS, CAS -> CAS; Bilinear / Nearest / Lanczos / SGSR have no sharpening). The temporal AA
        // used to run at the internal resolution and the spatial upscaler magnified the result: with TAA + NIS the gaps between the cubes blinked
        // while going back and forth (0.337 / 0.306; TAAU 0.146 / 0.137), a non-standard FXAA was added to the output to hide NIS's steps (149),
        // and FSR AA + NIS was blurry (74 / 61 / 65 % of the native FSR AA detail; 84 / 67 / 72 % when FSR 2 magnifies)
        if (!camera.Orthographic && m_Upscaler != UpscalerMode::None && !AntiAliasing::IsSupersampling(m_AAMode))
        {
            const bool spatial = m_Upscaler == UpscalerMode::NIS || m_Upscaler == UpscalerMode::FSR1 || m_Upscaler == UpscalerMode::CAS ||
                                 m_Upscaler == UpscalerMode::Bilinear || m_Upscaler == UpscalerMode::NearestNeighbor ||
                                 m_Upscaler == UpscalerMode::Lanczos || m_Upscaler == UpscalerMode::SGSR;
            UpscalerMode twin = UpscalerMode::None;
            switch (m_AAMode)
            {
                case AntiAliasingMode::TAA:
                case AntiAliasingMode::TAA_FXAA: twin = UpscalerMode::TAAU; break;
                case AntiAliasingMode::FSRAA: twin = UpscalerMode::FSR2; break;
                case AntiAliasingMode::DLAA: twin = UpscalerMode::DLSS; break;
                case AntiAliasingMode::XeSSAA: twin = UpscalerMode::XeSS; break;
                default:
                    // With Temporal Stability on, FXAA / SMAA / SMAA T2x also accumulate with the TAA resolve (jittered): TAAU does the
                    // magnification as with TAA. With the spatial NIS magnification the gaps between the cubes blinked at 0.362 / 0.346 while
                    // going back and forth (the old TAA + NIS problem)
                    if (UsesTAAResolve(m_AAMode, settings))
                        twin = UpscalerMode::TAAU;
                    break;
            }
            if (spatial && twin != UpscalerMode::None && AntiAliasing::ResolveUpscalerForThisSystem(twin) == twin)
            {
                // FSR 2 sharpens with its own RCAS (NIS / CAS on top were worse at every scale, below on the FSR 2 path);
                // Bilinear / Nearest / Lanczos / SGSR have no sharpening
                const bool sharpens = m_Upscaler == UpscalerMode::NIS || m_Upscaler == UpscalerMode::FSR1 || m_Upscaler == UpscalerMode::CAS;
                m_SpatialSharpener = twin != UpscalerMode::FSR2 && sharpens ? m_Upscaler : UpscalerMode::None;
                m_Upscaler = twin;
            }
        }
        m_UseFSR2 = !camera.Orthographic && (m_Upscaler == UpscalerMode::FSR2 || m_AAMode == AntiAliasingMode::FSRAA);
        {
            const bool temporalUpscaler = IsLDRTemporalUpscaler(m_Upscaler) || m_Upscaler == UpscalerMode::FSR2 || m_Upscaler == UpscalerMode::DLSS
                                       || m_Upscaler == UpscalerMode::XeSS || m_Upscaler == UpscalerMode::MetalFX || m_Upscaler == UpscalerMode::PSSR
                                       || m_Upscaler == UpscalerMode::TSR;
            m_FSR2AtRenderRes = m_UseFSR2 && m_AAMode == AntiAliasingMode::FSRAA && m_Upscaler != UpscalerMode::None && !temporalUpscaler;
        }
        // If DLSS failed while running (NGX, the driver): the upscaler is FSR 1, TAA instead of
        // DLAA
        if (m_DLSS && m_DLSS->HasFailed())
        {
            if (m_Upscaler == UpscalerMode::DLSS)
                m_Upscaler = UpscalerMode::FSR1;
            if (m_AAMode == AntiAliasingMode::DLAA)
                m_AAMode = AntiAliasingMode::TAA;
        }
        m_UseDLSS = !camera.Orthographic && (m_Upscaler == UpscalerMode::DLSS || m_AAMode == AntiAliasingMode::DLAA);
        if (m_XeSS && m_XeSS->HasFailed())
        {
            if (m_Upscaler == UpscalerMode::XeSS)
                m_Upscaler = UpscalerMode::FSR1;
            if (m_AAMode == AntiAliasingMode::XeSSAA)
                m_AAMode = AntiAliasingMode::TAA;
        }
        m_UseXeSS = !camera.Orthographic && (m_Upscaler == UpscalerMode::XeSS || m_AAMode == AntiAliasingMode::XeSSAA);
        if (m_MetalFX && m_MetalFX->HasFailed() && m_Upscaler == UpscalerMode::MetalFX)
            m_Upscaler = UpscalerMode::FSR1;
        m_UseMetalFX = !camera.Orthographic && m_Upscaler == UpscalerMode::MetalFX;
        m_CASSharpen = plan.CASSharpen;
        m_CASStrength = std::clamp(AntiAliasing::IsLegacyUpscaler(settings.AntiAliasing) ? settings.UpscaleSharpness : settings.SharpenAmount, 0.0f, 1.0f);
    }

    uint32_t PostProcessStack::GetSceneColorTexture() const
    {
        if (m_Samples > 1 && m_ResolvedFramebuffer)
            return m_ResolvedFramebuffer->GetColorAttachmentRendererID();
        return m_SceneFramebuffer ? m_SceneFramebuffer->GetColorAttachmentRendererID() : 0;
    }

    uint32_t PostProcessStack::GetSceneDepthTexture() const
    {
        if (m_Samples > 1 && m_ResolvedFramebuffer)
            return m_ResolvedFramebuffer->GetDepthAttachmentRendererID();
        return m_SceneFramebuffer ? m_SceneFramebuffer->GetDepthAttachmentRendererID() : 0;
    }

    void PostProcessStack::CopySceneDepthTo(uint32_t framebuffer, uint32_t width, uint32_t height) const
    {
        const uint32_t source = (m_Samples > 1 && m_ResolvedFramebuffer) ? m_ResolvedFramebuffer->GetRendererID()
                              : (m_SceneFramebuffer ? m_SceneFramebuffer->GetRendererID() : 0u);
        if (!source || !framebuffer || !m_Width || !m_Height || !width || !height)
            return;
        // The target keeps the usual depth, the scene's is stored the other way round (Renderer/SceneDepth.h): a program has to turn it.
        // SSAA and upscaling: the scene has another size than the target. Only OpenGL promises to scale depth in a blit; elsewhere the target kept its cleared depth, and what
        // is drawn over the image afterwards (Screen UI in Scene, debug drawing) covered the objects in front of it
        if (auto shader = PostProcess::GetShader("DepthCopy"); (width != m_Width || height != m_Height || SceneDepth::Reversed()) && Valid(shader))
        {
            GLint viewport[4], depthFunc = GL_LESS, drawTarget = 0, readTarget = 0;
            GLboolean colorMask[4], depthMask = GL_TRUE;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawTarget);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readTarget);
            glGetIntegerv(GL_VIEWPORT, viewport);
            glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
            glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
            glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
            const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST), cull = glIsEnabled(GL_CULL_FACE);
            glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
            glViewport(0, 0, (GLsizei)width, (GLsizei)height);
            glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_ALWAYS);
            glEnable(GL_DEPTH_TEST);
            glDisable(GL_CULL_FACE);
            shader->Bind();
            shader->SetInt("u_Depth", 0);
            shader->SetFloat2("u_Scale", { (float)m_Width / (float)width, (float)m_Height / (float)height });
            BindTexture(0, GetSceneDepthTexture());
            PostProcess::DrawWithoutBuffers(3);
            BindTexture(0, 0);
            glColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
            glDepthMask(depthMask);
            glDepthFunc((GLenum)depthFunc);
            if (!depthTest) glDisable(GL_DEPTH_TEST);
            if (cull) glEnable(GL_CULL_FACE);
            glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)drawTarget);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)readTarget);
            return;
        }
        glBlitNamedFramebuffer(source, framebuffer, 0, 0, (GLint)m_Width, (GLint)m_Height, 0, 0, (GLint)width, (GLint)height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    }

    void PostProcessStack::RunSSAO(const PostProcessSettings& settings, const RenderCamera& camera, float time)
    {
        CQ_PROFILE_GPU("SSAO");
        // 340: more samples with settings that enlarge the occlusion (Intensity x Power from 2 to 4: 1 -> 4 sets, 16 -> 64 samples). The default
        // settings use one set: SSAOSingle.cqsh has no outer loop (0.59.3: the Windows ARM64 runner's software renderer (WARP) crashed in its pixel
        // shader JIT on SSAO's nested loops)
        const float aoGain = std::max(settings.AOIntensity, 0.0f) * std::max(settings.AOPower, 0.0f);
        const int aoSets = 1 + (int)std::round(3.0f * std::clamp((aoGain - 2.0f) / 2.0f, 0.0f, 1.0f));
        auto ssao = PostProcess::GetShader(aoSets == 1 ? "SSAOSingle" : "SSAO");
        m_AOValid = false;
        // Liste 4 item 4: the previous drawing's occlusion is kept before this drawing overwrites it (TAA compares the two near moving objects)
        m_AOPrevValid = false;
        if (m_AOHasFrame && m_AOBlur.Texture)
        {
            std::swap(m_AOPrev, m_AOBlur);   // (drawn anew below, every pixel of it)
            m_AOPrevValid = true;
        }
        m_AOHasFrame = false;
        if (!Valid(ssao) || camera.Orthographic)
            return;

        // 316: with Ray Traced AO on, the occlusion is traced in the scene BVH (the same R8 target, then the same blur); SSAO if
        // not supported
        bool traced = false;
        if (settings.RayTracedAO)
        {
            CQ_PROFILE_GPU("Ray Traced AO");
            RayTracedEffects::AOInputs ain;
            ain.Depth = GetSceneDepthTexture();
            ain.ViewProj = JitteredProjection(camera) * camera.View;
            ain.CameraPos = camera.Position;
            ain.Radius = settings.AORadius;
            ain.Intensity = settings.AOIntensity;
            ain.Power = settings.AOPower;
            ain.Rays = settings.RTAORays;
            // In a jittered mode (TAA ...) the pattern rotates every frame and is averaged by the accumulation; fixed
            // without jitter (like SSAO)
            ain.Frame = m_JitterActive ? m_FrameIndex : 0u;
            traced = RayTracedEffects::TraceAO(ain, m_AO.Texture);
        }
        // If Full Resolution is off, SSAO at half resolution too (the old speed; the blur and depth-aware upsampling are the
        // same)
        const RenderTarget& aoSource = (traced || !settings.AOFullResolution) ? m_AO : m_AOFull;
        // Liste 4 item 2: an occlusion at the depth's resolution has its own blur program (the same weights with far fewer reads)
        auto blur = PostProcess::GetShader(aoSource.Width == m_Width && aoSource.Height == m_Height ? "SSAOBlurFull" : "SSAOBlur");
        if (!Valid(blur))
            return;
        glBindFramebuffer(GL_FRAMEBUFFER, aoSource.Framebuffer);
        glViewport(0, 0, aoSource.Width, aoSource.Height);
        if (!traced)
        {
            const uint32_t tiles = RunDepthTiles(GetSceneDepthTexture());
            glBindFramebuffer(GL_FRAMEBUFFER, aoSource.Framebuffer);
            glViewport(0, 0, aoSource.Width, aoSource.Height);
            ssao->Bind();
            ssao->SetInt("u_Tiles", 1);
            ssao->SetInt("u_HasTiles", tiles ? 1 : 0);
            BindTexture(1, tiles ? m_DepthTiles[0].Texture : 0);
            ssao->SetInt("u_Depth", 0);
            ssao->SetMat4("u_Projection", camera.Projection);
            ssao->SetMat4("u_InvProjection", glm::inverse(camera.Projection));
            ssao->SetFloat2("u_DepthTexel", glm::vec2(1.0f / m_Width, 1.0f / m_Height));
            ssao->SetFloat("u_Radius", settings.AORadius);
            ssao->SetFloat("u_Intensity", settings.AOIntensity);
            ssao->SetFloat("u_Power", settings.AOPower);
            ssao->SetFloat("u_Time", time);
            // The rotation pattern of the samples is fixed on screen (moving it every frame made the gaps between the pyramid's
            // cubes flicker in the shaded view, 340). In the Ambient Occlusion debug view with a temporal anti-aliasing it moves
            // every frame and the accumulation averages it: since 363 the debug view keeps the project's anti-aliasing instead of
            // a forced FXAA, which had blurred the pattern; with TAA the halos of strong AO were grainier than before (speckle
            // 0.017 -> 0.022), now 0.014 with a still and a moving camera flickering as before
            ssao->SetInt("u_NoiseFrame", (m_AOView && m_JitterActive) ? (int)(m_FrameIndex % 64u) : 0);
            ssao->SetInt("u_Sets", aoSets);
            BindTexture(0, GetSceneDepthTexture());
            CQ_PROFILE_GPU("SSAO Samples");
            DrawWhereGeometry(*ssao, aoSource, 1.0f);
        }

        EnsureTarget(m_AOBlur, aoSource.Width, aoSource.Height, GL_R8);
        glBindFramebuffer(GL_FRAMEBUFFER, m_AOBlur.Framebuffer);
        glViewport(0, 0, m_AOBlur.Width, m_AOBlur.Height);
        {
            // 326: the AO blur and upsampling compare with the view distance (the near / far plane from the OpenGL perspective matrix)
            const glm::mat4& P = camera.Projection;
            m_AONearFar = glm::vec2(P[3][2] / (P[2][2] - 1.0f), P[3][2] / (P[2][2] + 1.0f));
        }
        blur->Bind();
        blur->SetInt("u_AO", 0);
        blur->SetInt("u_Depth", 1);
        blur->SetFloat2("u_NearFar", m_AONearFar);
        blur->SetFloat2("u_TexelSize", glm::vec2(1.0f / aoSource.Width, 1.0f / aoSource.Height));
        // 286: with temporal upscaling (internal resolution < output, a jittered accumulation) the blur's width in output pixels is the
        // same as at native resolution: a 5x5 at the internal resolution widened by 1 / scale on screen and made the occlusion between
        // the cubes shallower. Only with temporal accumulation (jitter on): the remaining noise is averaged over the jitter phases;
        // unchanged with a spatial upscaler
        const float aoScale = (m_JitterActive && m_RenderScale < 0.999f) ? std::max(m_RenderScale, 0.25f) : 1.0f;
        // Narrower with temporal accumulation (the user's Ambient Occlusion: the gaps between the cubes looked paler than in 4x4 SSAA, whose
        // blur covers a quarter of the screen distance): the AO's own noise is averaged over the jitter phases, and the 5x5 blur's width
        // (about 1.5 pixels) spread the occlusion of a one-pixel crack over its neighbours. The weight of the spatial falloff x 11 at native
        // resolution, x 3 with an upscaler (whose scale factor above already widens the falloff). The noise of the 16 samples grows with
        // Intensity x Power (ao_extreme_noise: Radius 5, Intensity 4, Power 4): from 2 to 4 the blur goes back to the old width. Gap pixels
        // against 4x4 SSAA (the walking-stop test of 14 December): native TAA +12.2 -> about 0 levels, TAA + NIS +9 -> -1. Without jitter
        // (no temporal averaging) the blur is the old one
        const float aoNoise = std::clamp((settings.AOIntensity * settings.AOPower - 2.0f) * 0.5f, 0.0f, 1.0f);
        const float aoNarrow = m_JitterActive ? (aoScale < 0.999f ? 3.0f : 11.0f) : 1.0f;
        const float aoSharpen = 1.0f + (aoNarrow - 1.0f) * (1.0f - aoNoise);
        blur->SetFloat("u_SpatialScale", aoSharpen / (aoScale * aoScale));
        // Liste 4 item 4 (the user's photo of 22 December): the narrow blur's noise is averaged only by the temporal accumulation, and under /
        // around a moving object TAA cannot keep its history (the occlusion moves with the object and no motion vector describes that): it
        // either kept the old occlusion (light stripes in front of a pushed cube) or dropped its history and showed the noise (a hatched band
        // right under the cube's edge). Within the occlusion's reach of an opaque object that moved this or the previous frame the blur is the
        // wide one SSAA uses (clean in a single frame); everywhere else nothing changes
        {
            static std::vector<glm::vec4> s_AOBoxes;
            const bool narrow = aoSharpen > 1.0001f;
            if (!narrow || !Renderer3D::GetMovingOccluderBoxes(this, s_AOBoxes))
                s_AOBoxes.clear();
            // At most 32 boxes, and as few as possible. A thing made of parts has a box for each one, and a second one for where it was in the previous frame: a target of ten parts is twenty. What
            // lies (almost) in a box joins it, and with too many every further box joins the one that grows least. (All the rest in one box reached from target to target: everything between
            // them had the wide blur, which reads the whole 5 x 5 and is softer)
            constexpr size_t kMaxAOBoxes = 32;
            if (s_AOBoxes.size() > 2)
            {
                const float close = 0.05f * std::max(settings.AORadius, 0.01f);
                size_t kept = 1;
                for (size_t i = 1; i < s_AOBoxes.size() / 2; ++i)
                {
                    const glm::vec3 lo(s_AOBoxes[2 * i]), hi(s_AOBoxes[2 * i + 1]);
                    size_t best = kept;
                    float least = kept < kMaxAOBoxes ? close : 1e30f;
                    for (size_t k = 0; k < kept; ++k)
                    {
                        // How far a side of the kept box would move out
                        const glm::vec3 grows = glm::max(glm::vec3(s_AOBoxes[2 * k]) - lo, hi - glm::vec3(s_AOBoxes[2 * k + 1]));
                        const float most = std::max(grows.x, std::max(grows.y, grows.z));
                        if (most < least)
                        {
                            least = most;
                            best = k;
                        }
                    }
                    if (best == kMaxAOBoxes)   // (a box that is not a number)
                        continue;
                    if (best == kept)
                    {
                        s_AOBoxes[2 * kept] = s_AOBoxes[2 * i];
                        s_AOBoxes[2 * kept + 1] = s_AOBoxes[2 * i + 1];
                        ++kept;
                        continue;
                    }
                    s_AOBoxes[2 * best] = glm::min(s_AOBoxes[2 * best], s_AOBoxes[2 * i]);
                    s_AOBoxes[2 * best + 1] = glm::max(s_AOBoxes[2 * best + 1], s_AOBoxes[2 * i + 1]);
                }
                s_AOBoxes.resize(2 * kept);
            }
            blur->SetInt("u_MovingBoxCount", (int)(s_AOBoxes.size() / 2));
            blur->SetFloat4Array("u_MovingBoxes", s_AOBoxes.data(), (uint32_t)s_AOBoxes.size());
            if (!s_AOBoxes.empty())
            {
                blur->SetMat4("u_InvViewProj", glm::inverse(JitteredProjection(camera) * camera.View));
                const float reach = 2.0f * std::max(settings.AORadius, 0.01f);
                blur->SetFloat("u_AOReach", reach);
                blur->SetFloat("u_WideScale", 1.0f / (aoScale * aoScale));
                // Which boxes a surface can be in reach of: the screen's width, its height and the distance in 32 slices each, and for every slice the boxes that touch it (a bit for each
                // one, in two halves a float holds exactly). A pixel asks only for the distance to the boxes all three of its slices name: almost everywhere none
                constexpr int kSlices = 32;
                static_assert(kMaxAOBoxes <= 32);
                std::array<glm::uvec3, kSlices> touched{};
                float farthest = 0.0f;   // (nothing beyond it is in reach of any box: one comparison)
                const glm::mat4 toClip = JitteredProjection(camera) * camera.View;
                const glm::vec2 size((float)std::max(m_Width, 1u), (float)std::max(m_Height, 1u));
                const auto mark = [&](int axis, float from, float to, uint32_t bit) {
                    for (int k = (int)std::clamp(std::floor(from), 0.0f, kSlices - 1.0f); k <= (int)std::clamp(std::floor(to), 0.0f, kSlices - 1.0f); ++k)
                        touched[k][axis] |= bit;
                };
                const auto slice = [](float w) { return std::log2(std::max(w, 1e-3f)) * 4.0f + 8.0f; };   // (as in Include/SSAOBlurFragment.glsl)
                for (size_t i = 0; i + 1 < s_AOBoxes.size(); i += 2)
                {
                    const glm::vec3 from = glm::vec3(s_AOBoxes[i]) - reach * 1.01f, to = glm::vec3(s_AOBoxes[i + 1]) + reach * 1.01f;
                    glm::vec2 lo(1e9f), hi(-1e9f), range(1e9f, -1e9f);
                    for (int c = 0; c < 8; ++c)
                    {
                        const glm::vec4 q = toClip * glm::vec4((c & 1) ? to.x : from.x, (c & 2) ? to.y : from.y, (c & 4) ? to.z : from.z, 1.0f);
                        range = glm::vec2(std::min(range.x, q.w), std::max(range.y, q.w));
                        const glm::vec2 uv = glm::vec2(q) / std::max(q.w, 0.01f) * 0.5f + 0.5f;
                        lo = glm::min(lo, uv);
                        hi = glm::max(hi, uv);
                    }
                    if (range.y <= 0.0f)   // (all of it is behind the camera)
                        continue;
                    if (camera.Orthographic || range.x <= 0.01f)   // (around the camera: anywhere on the screen)
                    {
                        lo = glm::vec2(0.0f);
                        hi = glm::vec2(1.0f);
                    }
                    if (camera.Orthographic)
                        range = glm::vec2(0.0f, 1e9f);
                    const uint32_t bit = 1u << (uint32_t)(i / 2);
                    mark(0, (lo.x - 2.0f / size.x) * kSlices, (hi.x + 2.0f / size.x) * kSlices, bit);
                    mark(1, (lo.y - 2.0f / size.y) * kSlices, (hi.y + 2.0f / size.y) * kSlices, bit);
                    range.y = range.y * 1.01f + 0.02f;
                    mark(2, slice(range.x * 0.99f - 0.02f), slice(range.y), bit);
                    farthest = std::max(farthest, range.y);
                }
                std::array<glm::vec4, kSlices * 2> cells;
                for (int k = 0; k < kSlices; ++k)
                {
                    const glm::uvec3 low = touched[k] & 0xFFFFu, high = touched[k] >> 16u;
                    cells[k] = glm::vec4((float)low.x, (float)high.x, (float)low.y, (float)high.y);
                    cells[kSlices + k] = glm::vec4((float)low.z, (float)high.z, 0.0f, 0.0f);
                }
                blur->SetFloat4Array("u_MovingCells", cells.data(), (uint32_t)cells.size());
                blur->SetFloat("u_MovingFarthest", farthest);
            }
        }
        BindTexture(0, aoSource.Texture);
        BindTexture(1, GetSceneDepthTexture());
        DrawWhereGeometry(*blur, m_AOBlur, 1.0f);
        Renderer::GetStats().PostProcessPasses += 2;
        m_AOValid = true;
        m_AOHasFrame = true;
    }

    void PostProcessStack::RunBloom(const PostProcessSettings& settings)
    {
        CQ_PROFILE_GPU("Bloom");
        m_BloomResult = 0;
        auto bloom = PostProcess::GetShader("Bloom");
        if (!Valid(bloom))
            return;

        // The chain's first level has the OUTPUT's pixels (or the scene's, when it is drawn smaller), as SSAA's has, which starts at half its own size, twice the output's;
        // the others halve the output's size. It started at half the output's size without supersampling: every level covered twice as many output pixels as with SSAA, the
        // glow was wider and weaker, and a thin lit strip lost light (Liste 1 item 11)
        const uint32_t outW = std::max(m_OutputWidth, 1u), outH = std::max(m_OutputHeight, 1u);
        const bool super = m_Width >= outW * 2;
        const uint32_t fullW = super ? m_Width / 2 : outW, fullH = super ? m_Height / 2 : outH;
        const uint32_t bw = super ? fullW : std::min(m_Width, outW), bh = super ? fullH : std::min(m_Height, outH);
        if (m_BloomMips.empty() || m_BloomMips[0].Width != bw || m_BloomMips[0].Height != bh)
        {
            for (auto& rt : m_BloomMips) DestroyTarget(rt);
            for (auto& rt : m_BloomUp) DestroyTarget(rt);
            m_BloomMips.clear();
            m_BloomUp.clear();
            for (int i = 0; i < 7 && (fullW >> i) >= 4 && (fullH >> i) >= 4; ++i)
            {
                const uint32_t w = i == 0 ? bw : fullW >> i, h = i == 0 ? bh : fullH >> i;
                RenderTarget down, up;
                CreateTarget(down, w, h, GL_R11F_G11F_B10F);
                m_BloomMips.push_back(down);
                CreateTarget(up, w, h, GL_R11F_G11F_B10F);
                m_BloomUp.push_back(up);
            }
        }
        if (m_BloomMips.empty())
            return;

        bloom->Bind();
        bloom->SetInt("u_Source", 0);
        bloom->SetInt("u_Higher", 1);

        // Prefilter: scene -> mip0
        float knee = std::max(settings.BloomThreshold * settings.BloomKnee, 1e-4f);
        bloom->SetFloat4("u_Threshold", glm::vec4(settings.BloomThreshold, settings.BloomThreshold - knee, 2.0f * knee, 0.25f / knee));
        bloom->SetInt("u_Mode", m_BloomMips[0].Width == m_Width && m_BloomMips[0].Height == m_Height ? 3 : 0);   // (3: its pixels are the scene's)
        glBindFramebuffer(GL_FRAMEBUFFER, m_BloomMips[0].Framebuffer);
        glViewport(0, 0, m_BloomMips[0].Width, m_BloomMips[0].Height);
        bloom->SetFloat2("u_TexelSize", glm::vec2(0.5f / fullW, 0.5f / fullH));
        BindTexture(0, m_Source ? m_Source : GetSceneColorTexture());
        PostProcess::DrawFullscreenQuad();

        // Downsampling
        bloom->SetInt("u_Mode", 1);
        for (size_t i = 1; i < m_BloomMips.size(); ++i)
        {
            const auto& src = m_BloomMips[i - 1];
            const auto& dst = m_BloomMips[i];
            glBindFramebuffer(GL_FRAMEBUFFER, dst.Framebuffer);
            glViewport(0, 0, dst.Width, dst.Height);
            // (in the first level's case the pixels of the output, also when it has the scene's)
            bloom->SetFloat2("u_TexelSize", i == 1 ? glm::vec2(1.0f / fullW, 1.0f / fullH) : glm::vec2(1.0f / src.Width, 1.0f / src.Height));
            BindTexture(0, src.Texture);
            PostProcess::DrawFullscreenQuad();
        }

        // Upsampling (starting from the smallest)
        bloom->SetInt("u_Mode", 2);
        bloom->SetFloat("u_Scatter", glm::clamp(settings.BloomScatter, 0.0f, 1.0f));
        uint32_t current = m_BloomMips.back().Texture;
        uint32_t currentW = m_BloomMips.back().Width, currentH = m_BloomMips.back().Height;
        for (int i = (int)m_BloomMips.size() - 2; i >= 0; --i)
        {
            const auto& dst = m_BloomUp[i];
            glBindFramebuffer(GL_FRAMEBUFFER, dst.Framebuffer);
            glViewport(0, 0, dst.Width, dst.Height);
            bloom->SetFloat2("u_TexelSize", glm::vec2(1.0f / currentW, 1.0f / currentH));
            BindTexture(0, current);
            BindTexture(1, m_BloomMips[i].Texture);
            PostProcess::DrawFullscreenQuad();
            current = dst.Texture;
            currentW = dst.Width;
            currentH = dst.Height;
        }
        m_BloomResult = current;
        Renderer::GetStats().PostProcessPasses += (uint32_t)(m_BloomMips.size() * 2);
    }

    // 354 / 338: the contribution of a short-lived light change (the point light of the muzzle flash) is removed from the scene
    // (TransientLight.cqsh mode 0), the unlit HDR goes through Composite and is written into m_LDRUnlit. The temporal method (FSR 2, TAAU)
    // accumulates this unlit image, and this frame's lit / unlit difference is added to what is shown: the history never sees the flash
    // frame. False if there is no short change (Renderer3D::GetTransientLights is called every frame: the steady value of the lights is
    // tracked)
    bool PostProcessStack::TranslucencyReady() const
    {
        return m_TranslucencyDone && m_TranslucencyAfter.Width == m_Width && m_TranslucencyAfter.Height == m_Height
               && m_TranslucencyBefore.Width == m_Width && m_ParticleTransmittance.Width == m_Width && m_ParticleTransmittance.Height == m_Height;
    }

    uint32_t PostProcessStack::ResolveLDRParticleLayer(uint32_t lit)
    {
        auto pass = PostProcess::GetShader("TransientLight");
        if (!m_LDRSplitParticles || !Valid(pass) || m_LDR.Width != m_Width || m_LDR.Height != m_Height || m_LDRUnlit.Width != m_Width
            || m_LDRUnlit.Height != m_Height)
            return 0;
        const int ni = 1 - m_LDRLayerIndex;
        EnsureTarget(m_LDRLayer[ni], m_Width, m_Height, GL_RGBA16F);
        const RenderTarget& prev = m_LDRLayer[m_LDRLayerIndex];
        // The layer holds the short light change too (lit - unlit): not averaged in a flash frame or the frame after it (a faint flash on a dim
        // surface stayed below the brightness gate and came in at a quarter in its first frame: fire_edge_flash's TAA + NIS edges in the flash
        // frames, 4542 pixels off SSAA against 4000)
        const bool history = m_LDRLayerFrame + 1u == m_FrameIndex && m_HasPrevViewProj && prev.Width == m_Width && prev.Height == m_Height
                             && !m_LDRSplitLight && !m_LDRLayerHadLight;
        glBindFramebuffer(GL_FRAMEBUFFER, m_LDRLayer[ni].Framebuffer);
        glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
        pass->Bind();
        pass->SetInt("u_Mode", 5);
        pass->SetInt("u_Lit", 1);
        pass->SetInt("u_Unlit", 2);
        pass->SetInt("u_Transmittance", 3);
        pass->SetInt("u_LayerHistory", 4);
        pass->SetInt("u_Depth", 5);
        pass->SetInt("u_HasLayerHistory", history ? 1 : 0);
        pass->SetMat4("u_InvViewProj", m_FinalInvViewProj);
        pass->SetMat4("u_PrevViewProj", m_PrevViewProj);
        pass->SetFloat2("u_JitterUV", m_JitterActive ? m_JitterNDC * 0.5f : glm::vec2(0.0f));
        pass->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
        ClearTextureUnits({ 0 });   // u_Scene (not read by mode 5)
        BindTexture(1, lit);
        BindTexture(2, m_LDRUnlit.Texture);
        BindTexture(3, m_ParticleTransmittance.Texture);
        BindTexture(4, history ? prev.Texture : 0);
        BindTexture(5, GetSceneDepthTexture());
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses++;
        m_LDRLayerIndex = ni;
        m_LDRLayerFrame = m_FrameIndex;
        m_LDRLayerHadLight = m_LDRSplitLight;
        return m_LDRLayer[ni].Texture;
    }

    bool PostProcessStack::RenderLDRSplit(const PostProcessSettings& settings, bool historyValid, bool lightSplit)
    {
        m_LDRSplitParticles = false;
        m_LDRSplitLight = false;
        auto split = PostProcess::GetShader("TransientLight");
        if (!Valid(split))
            return false;
        uint32_t hdr = m_Source ? m_Source : GetSceneColorTexture();
        const bool particles = TranslucencyReady();
        if (particles)
        {
            // The scene without the particles (HDR): scene - (after - before), as native TAA's input
            EnsureTarget(m_TAAOpaqueInput, m_Width, m_Height, GL_RGBA16F);
            glBindFramebuffer(GL_FRAMEBUFFER, m_TAAOpaqueInput.Framebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            split->Bind();
            split->SetInt("u_Mode", 4);
            split->SetInt("u_Scene", 0);
            split->SetInt("u_Lit", 1);
            split->SetInt("u_Unlit", 2);
            ClearTextureUnits({ 3, 4, 5 });   // u_Transmittance / u_Layer / u_Depth (not read by mode 4)
            BindTexture(0, hdr);
            BindTexture(1, m_TranslucencyAfter.Texture);
            BindTexture(2, m_TranslucencyBefore.Texture);
            PostProcess::DrawFullscreenQuad();
            Renderer::GetStats().PostProcessPasses++;
            hdr = m_TAAOpaqueInput.Texture;
        }
        // The short light change from the particle-free scene (Renderer3D::GetTransientLights is called once per frame, as before)
        if (lightSplit && RenderTransientSplit(settings, historyValid, hdr))
        {
            m_LDRSplitParticles = particles;
            m_LDRSplitLight = true;
            return true;
        }
        if (!particles)
            return false;
        EnsureTarget(m_LDRUnlit, m_LDR.Width, m_LDR.Height, GL_RGBA8);
        RunComposite(settings, m_CompositeTime, &m_LDRUnlit, hdr);
        Renderer::GetStats().PostProcessPasses++;
        m_LDRSplitParticles = true;
        return true;
    }

    bool PostProcessStack::RenderTransientSplit(const PostProcessSettings& settings, bool historyValid, uint32_t source)
    {
        auto transientPass = PostProcess::GetShader("TransientLight");
        Renderer3D::TransientLights transient;
        if (!Valid(transientPass) || !Renderer3D::GetTransientLights(this, historyValid, transient))
            return false;
        EnsureTarget(m_TransientHDR, m_Width, m_Height, GL_RGBA16F);
        EnsureTarget(m_LDRUnlit, m_LDR.Width, m_LDR.Height, GL_RGBA8);
        glBindFramebuffer(GL_FRAMEBUFFER, m_TransientHDR.Framebuffer);
        glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
        transientPass->Bind();
        transientPass->SetInt("u_Mode", 0);
        transientPass->SetInt("u_Scene", 0);
        transientPass->SetInt("u_Depth", 1);
        transientPass->SetInt("u_GNormal", 2);
        transientPass->SetInt("u_GAlbedo", 3);
        transientPass->SetInt("u_BRDFLUT", 4);
        transientPass->SetMat4("u_InvViewProj", m_FinalInvViewProj);
        transientPass->SetFloat3("u_CameraPos", m_FinalCameraPos);
        transientPass->SetInt("u_PointCount", transient.PointCount);
        transientPass->SetInt("u_SpotCount", transient.SpotCount);
        for (int i = 0; i < transient.PointCount; ++i)
        {
            const auto& l = transient.Points[i];
            const std::string k = "[" + std::to_string(i) + "]";
            transientPass->SetFloat4("u_PointPosRange" + k, l.PositionRange);
            transientPass->SetFloat4("u_PointColor" + k, l.Color);
            transientPass->SetFloat4("u_PointAtten" + k, l.Attenuation);
            transientPass->SetFloat4("u_PointProfile0" + k, l.Profile0);
            transientPass->SetFloat4("u_PointProfile1" + k, l.Profile1);
        }
        for (int i = 0; i < transient.SpotCount; ++i)
        {
            const auto& l = transient.Spots[i];
            const std::string k = "[" + std::to_string(i) + "]";
            transientPass->SetFloat4("u_SpotPosRange" + k, l.PositionRange);
            transientPass->SetFloat4("u_SpotColor" + k, l.Color);
            transientPass->SetFloat4("u_SpotDirCos" + k, l.Direction);
            transientPass->SetFloat4("u_SpotAttenCosInner" + k, l.Attenuation);
            transientPass->SetFloat4("u_SpotProfile0" + k, l.Profile0);
            transientPass->SetFloat4("u_SpotProfile1" + k, l.Profile1);
        }
        BindTexture(0, source ? source : (m_Source ? m_Source : GetSceneColorTexture()));
        BindTexture(1, GetSceneDepthTexture());
        BindTexture(2, GetSceneNormalTexture());
        BindTexture(3, GetSceneAlbedoTexture());
        BindTexture(4, EnvironmentMap::GetBRDFLUT());
        PostProcess::DrawFullscreenQuad();
        RunComposite(settings, m_CompositeTime, &m_LDRUnlit, m_TransientHDR.Texture);
        Renderer::GetStats().PostProcessPasses += 2;
        return true;
    }

    // The settings of the composite's display chain (Include/Display.glsl) and of what goes into it, for the bound program; the textures: BindDisplayTextures
    void PostProcessStack::SetDisplayUniforms(Shader& shader, const PostProcessSettings& settings, float time)
    {
        const bool on = settings.Enabled;
        shader.SetInt("u_Scene", 0);
        shader.SetInt("u_Bloom", 1);
        shader.SetInt("u_AO", 2);
        shader.SetInt("u_Depth", 3);
        shader.SetFloat2("u_AONearFar", m_AONearFar);
        shader.SetInt("u_LitScene", m_LitScene ? 1 : 0);
        shader.SetInt("u_UseBloom", (on && settings.Bloom && m_BloomResult) ? 1 : 0);
        // Only if AO was computed this frame (skipped with an orthographic camera; an old result is
        // not used)
        shader.SetInt("u_UseAO", ((on || m_AOView) && settings.AmbientOcclusion && m_AOBlur.Texture && m_AOValid && !m_AOApplied) ? 1 : 0);
        // 290: AO only on the indirect lighting (Unreal / HDRP); on the whole colour if there is no attachment
        // (the AO view, orthographic ...)
        const uint32_t indirect = GetSceneIndirectTexture();
        shader.SetInt("u_Indirect", 5);
        // 356: if native TAA resolved this frame, the tone mapper base with its accumulated geometry coverage (a binary decision from
        // the jittered depth made the edge against the sky flash with the jitter cycle)
        const bool toeCoverage = m_TAAResolved && m_TAACoverageValid && m_TAACoverageFrame == m_FrameIndex && m_TAACoverage[m_HistoryIndex].Texture;
        shader.SetInt("u_ToeCoverage", 6);
        shader.SetInt("u_HasToeCoverage", toeCoverage ? 1 : 0);
        shader.SetInt("u_AOIndirectOnly", indirect && !m_AOView ? 1 : 0);
        shader.SetInt("u_AutoExposure", 4);
        shader.SetInt("u_UseAutoExposure", m_UseAutoExposure ? 1 : 0);
        shader.SetFloat2("u_AutoExposureRange", glm::vec2(settings.AutoExposureMin, std::max(settings.AutoExposureMax, settings.AutoExposureMin)));
        shader.SetFloat("u_AutoExposureCompensation", settings.AutoExposureCompensation);
        shader.SetFloat("u_BloomIntensity", settings.BloomIntensity);
        shader.SetFloat3("u_BloomTint", settings.BloomTint);
        shader.SetFloat("u_Exposure", on ? std::exp2(settings.Exposure) : 1.0f);
        shader.SetInt("u_Tonemapper", on ? (int)settings.Tonemap : 0);
        shader.SetInt("u_UseGrading", (on && settings.ColorGrading) ? 1 : 0);
        shader.SetFloat("u_Contrast", settings.Contrast);
        shader.SetFloat("u_Saturation", settings.Saturation);
        shader.SetFloat3("u_WhiteBalance", WhiteBalance(settings.Temperature, settings.Tint));
        shader.SetFloat3("u_Lift", settings.Lift);
        shader.SetFloat3("u_Gamma", settings.Gamma);
        shader.SetFloat3("u_Gain", settings.Gain);
        shader.SetInt("u_UseVignette", (on && settings.Vignette) ? 1 : 0);
        shader.SetFloat("u_VignetteIntensity", settings.VignetteIntensity);
        shader.SetFloat("u_VignetteSmoothness", settings.VignetteSmoothness);
        shader.SetFloat3("u_VignetteColor", settings.VignetteColor);
        shader.SetInt("u_UseCA", (on && settings.ChromaticAberration) ? 1 : 0);
        shader.SetFloat("u_CAIntensity", settings.ChromaticAberrationIntensity);
        shader.SetInt("u_UseGrain", (on && settings.FilmGrain) ? 1 : 0);
        shader.SetFloat("u_GrainIntensity", settings.FilmGrainIntensity);
        shader.SetFloat("u_Time", time);
        shader.SetFloat("u_DitherOffset", m_DitherAnimate ? 5.588238f * (float)(m_DitherFrame & 63u) : 0.0f);
        shader.SetFloat2("u_ScreenSize", glm::vec2((float)m_Width, (float)m_Height));
    }

    // Units 0 - 6: the scene colour, bloom, ambient occlusion, depth, auto exposure, the indirect light and native TAA's coverage
    void PostProcessStack::BindDisplayTextures(uint32_t scene)
    {
        const bool toeCoverage = m_TAAResolved && m_TAACoverageValid && m_TAACoverageFrame == m_FrameIndex && m_TAACoverage[m_HistoryIndex].Texture;
        BindTexture(0, scene);
        BindTexture(1, m_BloomResult);
        BindTexture(2, m_AOBlur.Texture);
        BindTexture(3, GetSceneDepthTexture());
        BindTexture(4, m_UseAutoExposure ? m_Adapt[m_AdaptIndex].Texture : 0);
        BindTexture(5, GetSceneIndirectTexture());
        BindTexture(6, toeCoverage ? m_TAACoverage[m_HistoryIndex].Texture : 0);
    }

    // Can RunSunShadow draw: its programs and this frame's shadow map are there
    bool PostProcessStack::SunShadowReady() const
    {
        const ShadowPass& shadows = Renderer3D::GetShadowPass();
        return s_TAAUSunShadow && shadows.HasValidData() && shadows.GetAtlasTextureID() && Valid(PostProcess::GetShader("SunLit")) && Valid(PostProcess::GetShader("SunNow"))
            && Valid(PostProcess::GetShader("TAAUStillRegions"));
    }

    // The two passes that take the moving shadows out of TAAU's history (SunLit.cqsh, SunNow.cqsh)
    bool PostProcessStack::RunSunShadow(const PostProcessSettings& settings, uint32_t input, uint32_t exactDepth, uint32_t outW, uint32_t outH, uint32_t regionMap)
    {
        if (!exactDepth || !SunShadowReady())
            return false;
        const uint32_t atlas = Renderer3D::GetShadowPass().GetAtlasTextureID();
        auto lit = PostProcess::GetShader("SunLit"), now = PostProcess::GetShader("SunNow");
        CQ_PROFILE_GPU("Moving Shadows");
        // The regions of 16x16 output pixels in reach of a moving shadow (the mask's r): the two passes are drawn only there, over the rest of the picture the clear values say "nothing here"
        // (regionMap: a map that has these marked and maybe more, made for another pass of this frame)
        if (!regionMap)
        {
            auto regions = PostProcess::GetShader("TAAUStillRegions");
            EnsureTarget(m_TAAUSunRegions, (outW + 15) / 16, (outH + 15) / 16, GL_R8);
            glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUSunRegions.Framebuffer);
            glViewport(0, 0, (GLsizei)m_TAAUSunRegions.Width, (GLsizei)m_TAAUSunRegions.Height);
            regions->Bind();
            regions->SetFloat2("u_OutTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
            regions->SetInt("u_Mask", 0);
            regions->SetInt("u_HasMask", 1);
            regions->SetInt("u_HasReactive", 0);
            regions->SetInt("u_MotionTiles", 1);
            regions->SetInt("u_HasMotionTiles", 0);
            regions->SetFloat2("u_InSize", glm::vec2((float)m_Width, (float)m_Height));
            regions->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
            BindTexture(0, m_TAAUMask.Texture);
            BindTexture(1, 0);
            PostProcess::DrawFullscreenQuad();
            regionMap = m_TAAUSunRegions.Texture;
        }
        const uint32_t regionsW = (outW + 15) / 16, regionsH = (outH + 15) / 16;
        const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
        const auto drawInto = [&](Shader& shader, RenderTarget& first, const RenderTarget& second, const glm::vec4& firstEmpty, const glm::vec4& secondEmpty)
        {
            shader.SetInt("u_RegionMask", 12);
            shader.SetInt("u_Regions", 1);
            shader.SetInt("u_RegionValue", 2);
            shader.SetFloat2("u_Texel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
            BindTexture(12, regionMap);
            glNamedFramebufferTexture(first.Framebuffer, GL_COLOR_ATTACHMENT1, second.Texture, 0);
            glNamedFramebufferDrawBuffers(first.Framebuffer, 2, buffers);
            glBindFramebuffer(GL_FRAMEBUFFER, first.Framebuffer);
            glViewport(0, 0, (GLsizei)first.Width, (GLsizei)first.Height);
            glClearBufferfv(GL_COLOR, 0, &firstEmpty[0]);   // (of the bound framebuffer: the Vulkan / Direct3D back end has no clear by name)
            glClearBufferfv(GL_COLOR, 1, &secondEmpty[0]);
            PostProcess::DrawWithoutBuffers(PostProcess::RegionVertices(regionsW, regionsH));
            glNamedFramebufferDrawBuffers(first.Framebuffer, 1, buffers);
            glNamedFramebufferTexture(first.Framebuffer, GL_COLOR_ATTACHMENT1, 0, 0);
            Renderer::GetStats().PostProcessPasses++;
        };
        EnsureTarget(m_TAAUSunLit, m_Width, m_Height, GL_RGBA16F);
        EnsureTarget(m_TAAUSunTone, m_Width, m_Height, GL_RGBA16F);
        lit->Bind();
        SetDisplayUniforms(*lit, settings, m_CompositeTime);
        lit->SetInt("u_BackgroundExchange", 0);
        lit->SetInt("u_Current", 7);
        lit->SetInt("u_Mask", 8);
        lit->SetInt("u_GNormal", 9);
        lit->SetInt("u_GAlbedo", 10);
        lit->SetInt("u_BRDFLUT", 11);
        lit->SetMat4("u_InvViewProj", m_FinalInvViewProj);
        lit->SetFloat3("u_CameraPos", m_FinalCameraPos);
        // (the scene the input was composited from: RenderLDRSplit)
        BindDisplayTextures(m_LDRSplitLight ? m_TransientHDR.Texture : m_LDRSplitParticles ? m_TAAOpaqueInput.Texture : m_Source ? m_Source : GetSceneColorTexture());
        BindTexture(7, input);
        BindTexture(8, m_TAAUMask.Texture);
        BindTexture(9, GetSceneNormalTexture());
        BindTexture(10, GetSceneAlbedoTexture());
        BindTexture(11, EnvironmentMap::GetBRDFLUT());
        drawInto(*lit, m_TAAUSunLit, m_TAAUSunTone, glm::vec4(0.0f), glm::vec4(0.0f));

        const int next = m_TAAUSunIndex ^ 1;
        for (int i = 0; i < 2; ++i)
        {
            m_TAAUSunValid = m_TAAUSunValid && m_TAAUSunNow[i].Width == outW && m_TAAUSunNow[i].Height == outH;
            EnsureTarget(m_TAAUSunNow[i], outW, outH, GL_RGBA16F);
            EnsureTarget(m_TAAUSunState[i], outW, outH, GL_RGBA16F);
        }
        now->Bind();
        now->SetInt("u_ExactDepth", 0);
        now->SetInt("u_Mask", 1);
        now->SetInt("u_Depth", 2);
        now->SetInt("u_Tone", 3);
        now->SetInt("u_BeforeNow", 4);
        now->SetInt("u_BeforeState", 5);
        now->SetInt("u_ShadowMap", 6);
        now->SetInt("u_HasBefore", m_TAAUSunValid ? 1 : 0);
        now->SetMat4("u_InvViewProjNow", glm::inverse(m_FinalViewProj));
        now->SetFloat2("u_InSize", glm::vec2((float)m_Width, (float)m_Height));
        now->SetFloat2("u_OutTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
        now->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
        now->SetFloat2("u_ProjZ", ExactDepth::ProjZ(m_FinalProjection));
        BindTexture(0, exactDepth);
        BindTexture(1, m_TAAUMask.Texture);
        BindTexture(2, GetSceneDepthTexture());
        BindTexture(3, m_TAAUSunTone.Texture);
        BindTexture(4, m_TAAUSunNow[m_TAAUSunIndex].Texture);
        BindTexture(5, m_TAAUSunState[m_TAAUSunIndex].Texture);
        BindTexture(6, atlas);
        drawInto(*now, m_TAAUSunNow[next], m_TAAUSunState[next], glm::vec4(0.0f), glm::vec4(1.0f));
        BindTexture(12, 0);
        m_TAAUSunIndex = next;
        m_TAAUSunValid = true;
        return true;
    }

    void PostProcessStack::RunComposite(const PostProcessSettings& settings, float time, RenderTarget* target, uint32_t source)
    {
        CQ_PROFILE_GPU("Composite");
        auto composite = PostProcess::GetShader("Composite");
        RenderTarget& dst = target ? *target : m_LDR;
        if (!target)
        {
            m_CompositeTime = time;
            ++m_DitherFrame;
            m_FogDeltaValid = false;
        }
        // 367: second output, the display-space difference between this frame's fog and the previous camera's fog (TAAU, see Render).
        // The target exists for as long as a filter wants it, from the first frame of the mode on, like the filters' own targets (created
        // in the frame the camera first moved, e.g. a shot's recoil, the new allocation hit the radeonsi first-use race, f016b689, and TAAU
        // showed 32 x 32 blocks of stale memory over the ceiling). It is allocated outside the target pool and deleted, not pooled: taking
        // a pooled texture of the internal size left the lazily made targets of a shot's first light change (RenderTransientSplit) without
        // one, they were allocated fresh in that frame and the same race put a checkerboard over the ceiling in 3 of 8 runs
        if (!target)
        {
            if (m_WantFogDelta && (!m_FogDelta.Texture || m_FogDelta.Width != dst.Width || m_FogDelta.Height != dst.Height))
            {
                DestroyTarget(m_FogDelta);   // no framebuffer: deleted, never pooled
                glCreateTextures(GL_TEXTURE_2D, 1, &m_FogDelta.Texture);
                glTextureStorage2D(m_FogDelta.Texture, 1, GL_RGBA16F, (GLsizei)dst.Width, (GLsizei)dst.Height);
                glTextureParameteri(m_FogDelta.Texture, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTextureParameteri(m_FogDelta.Texture, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glTextureParameteri(m_FogDelta.Texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTextureParameteri(m_FogDelta.Texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                glClearTexImage(m_FogDelta.Texture, 0, GL_RGBA, GL_FLOAT, zero);
                m_FogDelta.Width = dst.Width;
                m_FogDelta.Height = dst.Height;
                m_SyncAfterRebuild = 3; m_OpaqueSyncFrames = 1;   // new allocation: driver race on first use (f016b689)
            }
            else if (!m_WantFogDelta && m_FogDelta.Texture)
                DestroyTarget(m_FogDelta);
        }
        const bool fogDelta = !target && m_FogDeltaRun && m_FogDelta.Texture && Valid(composite);
        glBindFramebuffer(GL_FRAMEBUFFER, dst.Framebuffer);
        glViewport(0, 0, dst.Width, dst.Height);
        if (!Valid(composite))
            return;
        if (fogDelta)
        {
            const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
            glNamedFramebufferTexture(dst.Framebuffer, GL_COLOR_ATTACHMENT1, m_FogDelta.Texture, 0);
            glNamedFramebufferDrawBuffers(dst.Framebuffer, 2, buffers);
        }

        composite->Bind();
        SetDisplayUniforms(*composite, settings, time);
        composite->SetInt("u_FogDelta", fogDelta ? 1 : 0);
        composite->SetInt("u_BackgroundExchange", 0);
        composite->SetInt("u_BackgroundNow", 7);
        composite->SetInt("u_BackgroundBefore", 8);
        if (fogDelta)
        {
            composite->SetMat4("u_FogInvViewProj", m_FogInvViewProj);
            composite->SetFloat3("u_FogCameraPos", m_FogCameraPos);
            composite->SetFloat3("u_FogPrevCameraPos", m_FogPrevCameraPos);
        }

        BindDisplayTextures(source ? source : (m_Source ? m_Source : GetSceneColorTexture()));
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses++;
        if (fogDelta)
        {
            const GLenum buffer = GL_COLOR_ATTACHMENT0;
            glNamedFramebufferDrawBuffers(dst.Framebuffer, 1, &buffer);
            glNamedFramebufferTexture(dst.Framebuffer, GL_COLOR_ATTACHMENT1, 0, 0);
            m_FogDeltaValid = true;
        }
        if (!target)
            ExchangeBackgroundInDisplayHistories(*composite, settings.Exposure);
    }

    // The composite's program is bound with this frame's settings
    void PostProcessStack::ExchangeBackgroundInDisplayHistories(Shader& composite, float exposure)
    {
        const uint32_t image = Renderer3D::GetBackgroundImage();
        if (!image || !HasBackgroundBefore() || m_BackgroundExchangedFrame == m_FrameIndex)
            return;
        m_BackgroundExchangedFrame = m_FrameIndex;
        struct History { uint32_t Texture, Width, Height; glm::vec2 JitterUV{ 0.0f }; };
        std::vector<History> histories;
        const auto add = [&histories](bool valid, const RenderTarget& rt) { if (valid && rt.Texture) histories.push_back({ rt.Texture, rt.Width, rt.Height }); };
        add(m_TAAUValid, m_TAAUHistory[m_TAAUIndex]);
        add(m_SGSR2Valid, m_SGSR2History[m_SGSR2Index]);
        if (const RenderTarget& t2x = m_T2xHistory[m_T2xIndex]; m_T2xValid && t2x.Texture && m_T2xFormat == GL_RGBA16F)
            histories.push_back({ t2x.Texture, t2x.Width, t2x.Height, m_T2xJitterUV });   // the previous frame as it was drawn, with its jitter
        if (const uint32_t texture = m_FSR2Valid && m_FSR2 ? m_FSR2->HistoryTexture() : 0)
        {
            GLint w = 0, h = 0;
            glGetTextureLevelParameteriv(texture, 0, GL_TEXTURE_WIDTH, &w);
            glGetTextureLevelParameteriv(texture, 0, GL_TEXTURE_HEIGHT, &h);
            histories.push_back({ texture, (uint32_t)std::max(w, 1), (uint32_t)std::max(h, 1) });
            glMemoryBarrier(GL_FRAMEBUFFER_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);   // written by a compute pass
        }
        if (histories.empty())
            return;
        CQ_PROFILE_GPU("AR background in the display histories");
        composite.SetInt("u_FogDelta", 0);
        composite.SetInt("u_BackgroundExchange", 1);
        composite.SetMat4("u_BackgroundInvPrevViewProj", glm::inverse(m_PrevViewProj));
        composite.SetMat4("u_BackgroundViewProj", m_FinalViewProj);
        composite.SetFloat("u_BackgroundInvExposure", 1.0f / std::max(1e-4f, std::exp2(exposure)));
        composite.SetFloat2("u_BackgroundSceneJitterUV", m_JitterNDC * 0.5f);
        BindTexture(0, m_TranslucencyDone ? m_TranslucencyBefore.Texture : GetSceneColorTexture());
        BindTexture(3, m_BackgroundShare.Texture);   // u_Depth
        BindTexture(7, image);
        BindTexture(8, m_BackgroundBefore.Texture);
        if (!m_BackgroundFramebuffer)
            glCreateFramebuffers(1, &m_BackgroundFramebuffer);
        const GLboolean blend = glIsEnabled(GL_BLEND);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);   // alpha is the filters' state
        for (const History& h : histories)
        {
            glNamedFramebufferTexture(m_BackgroundFramebuffer, GL_COLOR_ATTACHMENT0, h.Texture, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, m_BackgroundFramebuffer);
            glViewport(0, 0, (GLsizei)h.Width, (GLsizei)h.Height);
            composite.SetFloat2("u_BackgroundJitterUV", h.JitterUV);
            PostProcess::DrawFullscreenQuad();
            Renderer::GetStats().PostProcessPasses++;
        }
        glNamedFramebufferTexture(m_BackgroundFramebuffer, GL_COLOR_ATTACHMENT0, 0, 0);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (!blend)
            glDisable(GL_BLEND);
        composite.SetInt("u_BackgroundExchange", 0);
    }

    // The TAA motion sharpness: the amount added to the TAA sharpening while the camera moves (Sharpen.cqsh,
    // 0..1)
    static constexpr float kTAAMotionSharpen = 0.6f;
    // The NIS sharpness = Upscaling Sharpness (default 0.5, NVIDIA's default). TAA + NIS (67 %) shows 100 / 95 / 85 % of the native
    // resolution's detail (ground / cubes / stairs; 286 still found it blurry: at 0.75 times 91 / 90 / 80 %). Full sharpness used to
    // magnify TAA's remaining jitter; with the holder on the TAA output before NIS, >16 levels 0.013 % on a still image (native TAA 0.026
    // %). Since 310 NIS magnifies only with non-temporal AA (FXAA / SMAA with Temporal Stability off, MSAA ...); no FXAA is added to the
    // output (149, as in Unreal)
    static constexpr float kNISSharpnessScale = 1.0f;
    // FSR AA + NIS: FSR 2's output is sharper than TAA's (107 % of the native resolution's detail at full sharpness, excessive); half
    // sharpness both matches the native detail and magnifies FSR 2's remaining jitter less (fsraa_flicker). In 285 the holder was moved
    // after NIS and FXAA; full sharpness doubled the flicker in the player view there too (>8 levels 0.33 % -> 1.0 %), half sharpness
    // stayed
    static constexpr float kNISSharpnessScaleFSR = 0.5f;
    static constexpr float kFSRMotionSharpnessAdd = 0.13f;
    // Liste 3 item 8: inside surfaces (no sky / depth step in the 3x3, FSR2GL::SetRcasInterior) the motion add is larger: the detail lost to
    // the history resampling is there, while silhouettes keep kFSRMotionSharpnessAdd (a larger add there brings out their stair steps,
    // fsr_wall_top_steps). Since Liste 1 item 3 the geometric edges get no motion add at all (ffx_fsr2_rcas.h CqGeometricEdge): the
    // walking / still high frequency fell 0.955 -> 0.949 (walk_edges_fsraa, limit 0.95), so the interior add is 0.28 (0.25: 0.949, 0.30:
    // 0.962 and the orbit flips 0.0617 -> 0.0645 %, 0.35: 0.981 and 0.0711 %; the still image is the same with any of them)
    static constexpr float kFSRMotionSharpnessAddInterior = 0.28f;
    // 310: TAA + NIS / FSR 1 / CAS: TAAU magnifies, the chosen upscaler only sharpens (after the holder). Half sharpness: 80 / 64 / 62 %
    // of the native FSR AA detail (old TAA + NIS 77 / 58 / 63 %), the gaps between the cubes 0.186 / 0.178 while going back and forth (old
    // 0.337 / 0.306), >8 levels 0.030 % while the camera is still (old 0.377 %). Full sharpness 101 / 80 / 76 % but 0.256 / 0.240 and
    // 0.072 %; quarter sharpness blurry
    static constexpr float kNISSharpnessScaleTAAU = 0.5f;
    // FXAA / SMAA with Temporal Stability + NIS (TAAU magnifies): full sharpness since FXAA / SMAA soften a little at the internal
    // resolution. FXAA: detail 87 / 71 / 68 % (old FXAA + NIS + FXAA 76 / 58 / 62 %), the gaps between the cubes 0.205 / 0.193 (old 0.318 /
    // 0.310), a still image 0.048 % (old 0.377 %); SMAA 93 / 74 / 70 %, 0.232 / 0.216, 0.066 %. At half sharpness FXAA 68 / 56 / 59 %
    // (blurrier than the old one)
    static constexpr float kNISSharpnessScaleTAAUSingleFrame = 1.0f;

    // Liste 3 item 8: FSR 2 resamples its history every frame while the camera moves, which makes the image about 10 % softer than still (walking /
    // still high frequency 0.904, SSAA 1.059); its RCAS sharpness rises by kFSRMotionSharpnessAdd while moving (smoothed, so stopping does not pop)
    float PostProcessStack::FSRMotionSharpness(float sharpness)
    {
        m_FSRNisMotion += ((m_CameraStill ? 0.0f : 1.0f) - m_FSRNisMotion) * 0.25f;
        return std::min(1.0f, sharpness + kFSRMotionSharpnessAdd * m_FSRNisMotion);
    }

    // The output buffer of a view can carry more attachments than the colour (the Viewport's entity ids, an integer attachment). The
    // final draws write the colour only: with every draw buffer enabled the unwritten outputs are undefined (OpenGL 4.6, 17.4.1; the
    // integer attachment even gets a float shader's result type) and radeonsi before Mesa 26.1 built the pixel shader's export format from
    // all of them (spi_shader_col_format). While this object lives the framebuffer draws to attachment 0 only; the draw buffers come back after
    struct ScopedColorZeroOnly
    {
        GLuint Fb = 0;
        GLenum Saved[8] = { GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE };
        GLsizei Count = 0;

        explicit ScopedColorZeroOnly(GLuint fb)
        {
            if (!fb)
                return;
            GLint previous = 0, maxBuffers = 0;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previous);
            glGetIntegerv(GL_MAX_DRAW_BUFFERS, &maxBuffers);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb);
            const GLsizei count = (GLsizei)std::min<GLint>(maxBuffers, 8);
            int enabled = 0;
            GLenum saved[8] = { GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE };
            for (GLsizei i = 0; i < count; ++i)
            {
                GLint b = GL_NONE;
                glGetIntegerv(GL_DRAW_BUFFER0 + i, &b);
                saved[i] = (GLenum)b;
                if (b != GL_NONE)
                    ++enabled;
            }
            if (enabled > 1 && saved[0] == GL_COLOR_ATTACHMENT0)
            {
                std::copy(saved, saved + 8, Saved);
                Count = count;
                Fb = fb;
                glNamedFramebufferDrawBuffer(fb, GL_COLOR_ATTACHMENT0);
            }
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)previous);
        }
        ~ScopedColorZeroOnly()
        {
            if (Fb)
                glNamedFramebufferDrawBuffers(Fb, Count, Saved);
        }
        ScopedColorZeroOnly(const ScopedColorZeroOnly&) = delete;
        ScopedColorZeroOnly& operator=(const ScopedColorZeroOnly&) = delete;
    };

    void PostProcessStack::RenderDirect(const PostProcessSettings& settings, bool litScene)
    {
        GLint outputFBO = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &outputFBO);
        const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        const auto copy = PostProcess::GetShader("DisplayCopy");
        if (Valid(copy))
        {
            // The game view's buffer has a second, integer attachment: a draw into the first one instead of a blit
            ScopedColorZeroOnly colorOnly((GLuint)outputFBO);
            GLint viewport[4];
            glGetIntegerv(GL_VIEWPORT, viewport);
            copy->Bind();
            copy->SetInt("u_Source", 0);
            copy->SetInt("u_Texels", m_PointUpscale || (viewport[2] == (GLint)m_Width && viewport[3] == (GLint)m_Height) ? 1 : 0);
            glBindTextureUnit(0, GetSceneColorTexture());
            PostProcess::DrawFullscreenQuad();
        }
        // The next frame: the same way or, when the setting changed, the first one of the usual chain
        m_AOHasFrame = m_AOPrevValid = false;
        m_HasPrevViewProj = false;
        m_WantDirect = false;
        if (WantsDirect(settings))
            SetDirectWishes(settings, litScene);
        m_ConfigStale = m_BeganConfigValid && !(WantedSceneConfig() == m_BeganConfig);
        ++m_FrameIndex;
        if (depthTest) glEnable(GL_DEPTH_TEST);
        if (blend) glEnable(GL_BLEND);
        if (cull) glEnable(GL_CULL_FACE);
    }

    void PostProcessStack::TrackPictureGrowth()
    {
        if (m_CameraStill || !m_HasPrevViewProj)
            return;
        // The camera's place now, seen from the previous frame: how far in front of it
        const glm::vec4 eye = glm::inverse(m_FinalViewProj)[2];
        const float ahead = std::abs(eye.w) > 1e-8f ? (m_PrevViewProj * glm::vec4(glm::vec3(eye) / eye.w, 1.0f)).w : 0.0f;
        m_PictureGrowth = glm::vec2(ahead, FocalScale(m_PrevViewProj, m_FinalViewProj));
    }

    void PostProcessStack::RunFinal(const PostProcessSettings& settings, uint32_t outputFramebuffer, const int outputViewport[4])
    {
        CQ_PROFILE_GPU("Final");
        // If the TAAU path runs it turns it back on (334: the opaque draws are recorded for the
        // exact depth)
        m_WantDepthReplayTAAU = false;
        m_LightChangesSplit = false;
        auto fxaa = PostProcess::GetShader("FXAA");
        auto sharpen = PostProcess::GetShader("Sharpen");
        // Without a temporal upscaler and for plain copies: the same without its parts for upscaled images, a third as long
        auto sharpenPlain = PostProcess::GetShader("SharpenPlain");
        if (!Valid(sharpenPlain))
            sharpenPlain = sharpen;
        const glm::vec2 invSize(1.0f / m_Width, 1.0f / m_Height);
        const AntiAliasingMode aa = m_AAMode;
        // TAA was resolved in HDR this frame (temporal methods); no TAA with an orthographic camera
        const bool taa = m_TAAResolved;
        const uint32_t outW = (uint32_t)std::max(outputViewport[2], 1), outH = (uint32_t)std::max(outputViewport[3], 1);
        // The internal resolution differs from the output: supersampling downscale or upscaling (except pixel art
        // magnification)
        const bool resample = !m_PointUpscale && (outW != m_Width || outH != m_Height);
        const GLint ldrFilter = m_PointUpscale ? GL_NEAREST : GL_LINEAR;
        glTextureParameteri(m_LDR.Texture, GL_TEXTURE_MIN_FILTER, ldrFilter);
        glTextureParameteri(m_LDR.Texture, GL_TEXTURE_MAG_FILTER, ldrFilter);
        glm::vec2 outOrigin((float)outputViewport[0], (float)outputViewport[1]);
        // 285: with FSR AA + a spatial upscaler the spatial pass is drawn into an intermediate target at the output size, and the
        // holder runs on top of it at the very end
        uint32_t outFBO = outputFramebuffer;
        int outVP[4] = { outputViewport[0], outputViewport[1], outputViewport[2], outputViewport[3] };
        bool holdAfterSpatial = false;
        uint32_t holdReactive = 0, holdMotion = 0;
        bool holdStill = false, holdReset = false;

        uint32_t cur = m_LDR.Texture;
        // A pass at the internal resolution: the result into the next intermediate target (m_Temp /
        // m_Temp2)
        auto internalPass = [&]() -> RenderTarget&
        {
            RenderTarget& dst = (cur == m_Temp.Texture) ? m_Temp2 : m_Temp;
            glBindFramebuffer(GL_FRAMEBUFFER, dst.Framebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            return dst;
        };
        auto toOutput = [&]()
        {
            glBindFramebuffer(GL_FRAMEBUFFER, outFBO);
            glViewport(outVP[0], outVP[1], outVP[2], outVP[3]);
        };

        // 1) Spatial anti-aliasing (at the internal resolution, on the tone-mapped image)
        // Temporal Stability: on top of the TAA resolve, SMAA / MLAA / CMAA / DEAA stay only on the pixels whose history TAA
        // rejected (below); FXAA does this inside itself (u_RejectOnly)
        const uint32_t beforeSpatial = cur;
        const bool rejectOnlySpatial = taa && (AntiAliasing::IsPostProcess(aa) || aa == AntiAliasingMode::SMAA_T2X || aa == AntiAliasingMode::GBAA || aa == AntiAliasingMode::SRAA) && aa != AntiAliasingMode::FXAA;
        if (aa == AntiAliasingMode::SMAA || aa == AntiAliasingMode::MLAA || aa == AntiAliasingMode::SMAA_T2X)
        {
            const bool mlaa = aa == AntiAliasingMode::MLAA;
            const bool t2x = aa == AntiAliasingMode::SMAA_T2X && m_JitterActive && !taa;
            auto edge = PostProcess::GetShader(mlaa ? "MLAAEdge" : "SMAAEdge");
            auto weights = PostProcess::GetShader(mlaa ? "MLAAWeights" : "SMAAWeights");
            auto neighborhood = PostProcess::GetShader("SMAABlend");
            if (Valid(edge) && Valid(weights) && Valid(neighborhood))
            {
                EnsureSMAATextures();
                const glm::vec4 metrics(1.0f / m_Width, 1.0f / m_Height, (float)m_Width, (float)m_Height);
                glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
                // Edges (pixels without edges are discarded: the target starts clean)
                glBindFramebuffer(GL_FRAMEBUFFER, m_SMAAEdges.Framebuffer);
                glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
                glClear(GL_COLOR_BUFFER_BIT);
                edge->Bind();
                edge->SetFloat4("u_RTMetrics", metrics);
                edge->SetInt("u_ColorTex", 0);
                BindTexture(0, cur);
                PostProcess::DrawFullscreenQuad();
                // Blend weights (area + search textures)
                glBindFramebuffer(GL_FRAMEBUFFER, m_SMAAWeights.Framebuffer);
                glClear(GL_COLOR_BUFFER_BIT);
                weights->Bind();
                weights->SetFloat4("u_RTMetrics", metrics);
                weights->SetInt("u_EdgesTex", 0);
                weights->SetInt("u_AreaTex", 1);
                weights->SetInt("u_SearchTex", 2);
                // SMAA T2x: the subsample indices matching this frame's jitter position
                weights->SetFloat4("u_SubsampleIndices", t2x ? SMAAT2xSubsampleIndices(m_FrameIndex) : glm::vec4(0.0f));
                BindTexture(0, m_SMAAEdges.Texture);
                BindTexture(1, m_SMAAAreaTex);
                BindTexture(2, m_SMAASearchTex);
                PostProcess::DrawFullscreenQuad();
                // Neighbourhood blending
                RenderTarget& dst = internalPass();
                neighborhood->Bind();
                neighborhood->SetFloat4("u_RTMetrics", metrics);
                neighborhood->SetInt("u_ColorTex", 0);
                neighborhood->SetInt("u_BlendTex", 1);
                BindTexture(0, cur);
                BindTexture(1, m_SMAAWeights.Texture);
                PostProcess::DrawFullscreenQuad();
                cur = dst.Texture;
                Renderer::GetStats().PostProcessPasses += 3;
                auto resolve = PostProcess::GetShader("SMAAT2xResolve");
                if (t2x && Valid(resolve))
                {
                    // The reprojected combination of the SMAA output of two frames; this frame's output (alpha: velocity) to
                    // the next frame
                    RenderTarget& out = internalPass();
                    const int ni = 1 - m_T2xIndex;
                    // Behind a live AR camera picture the previous frame exchanges the picture (a signed difference is added: not possible in RGBA8)
                    const uint32_t historyFormat = Renderer3D::GetBackgroundImage() ? GL_RGBA16F : GL_RGBA8;
                    if (m_T2xFormat != historyFormat)
                    {
                        DestroyTarget(m_T2xHistory[0]);
                        DestroyTarget(m_T2xHistory[1]);
                        m_T2xFormat = historyFormat;
                        m_T2xValid = false;
                    }
                    EnsureTarget(m_T2xHistory[0], m_Width, m_Height, historyFormat);
                    EnsureTarget(m_T2xHistory[1], m_Width, m_Height, historyFormat);
                    static GLuint s_T2xFramebuffer = 0;
                    if (!s_T2xFramebuffer)
                        glCreateFramebuffers(1, &s_T2xFramebuffer);
                    glNamedFramebufferTexture(s_T2xFramebuffer, GL_COLOR_ATTACHMENT0, out.Texture, 0);
                    glNamedFramebufferTexture(s_T2xFramebuffer, GL_COLOR_ATTACHMENT1, m_T2xHistory[ni].Texture, 0);
                    const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
                    glNamedFramebufferDrawBuffers(s_T2xFramebuffer, 2, buffers);
                    glBindFramebuffer(GL_FRAMEBUFFER, s_T2xFramebuffer);
                    glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
                    resolve->Bind();
                    resolve->SetInt("u_Current", 0);
                    resolve->SetInt("u_Previous", 1);
                    resolve->SetInt("u_Depth", 2);
                    resolve->SetInt("u_GNormal", 3);
                    resolve->SetInt("u_Velocity", 4);
                    const uint32_t normals = GetSceneNormalTexture();
                    resolve->SetInt("u_HasMotionFlag", normals ? 1 : 0);
                    resolve->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
                    resolve->SetInt("u_HistoryValid", (m_T2xValid && m_HasPrevViewProj) ? 1 : 0);
                    NoteTemporalStart(m_T2xValid && m_HasPrevViewProj);
                    resolve->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
                    resolve->SetMat4("u_InvViewProj", m_FinalInvViewProj);
                    resolve->SetMat4("u_PrevViewProj", m_PrevViewProj);
                    resolve->SetFloat2("u_Texel", invSize);
                    resolve->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
                    BindTexture(0, cur);
                    BindTexture(1, m_T2xHistory[m_T2xIndex].Texture);
                    BindTexture(2, GetSceneDepthTexture());
                    BindTexture(3, normals);
                    BindTexture(4, m_FinalHasVelocity ? m_Velocity.Texture : 0);
                    PostProcess::DrawFullscreenQuad();
                    cur = out.Texture;
                    m_T2xIndex = ni;
                    m_T2xValid = true;
                    m_T2xJitterUV = m_JitterNDC * 0.5f;
                    Renderer::GetStats().PostProcessPasses++;
                }
            }
        }
        else if (aa == AntiAliasingMode::CMAA)
        {
            // CMAA2 works in place: the input is copied into an intermediate target, only edge
            // pixels change
            RenderTarget& dst = internalPass();
            glCopyImageSubData(cur, GL_TEXTURE_2D, 0, 0, 0, 0, dst.Texture, GL_TEXTURE_2D, 0, 0, 0, 0, (GLsizei)m_Width, (GLsizei)m_Height, 1);
            RunCMAA2(dst.Texture);
            cur = dst.Texture;
        }
        else if (aa == AntiAliasingMode::GBAA && m_GeometryReady && Valid(PostProcess::GetShader("GBAAResolve")))
        {
            auto gbaa = PostProcess::GetShader("GBAAResolve");
            RenderTarget& dst = internalPass();
            gbaa->Bind();
            gbaa->SetInt("u_Color", 0);
            gbaa->SetInt("u_Edges", 1);
            gbaa->SetFloat2("u_Texel", invSize);
            BindTexture(0, cur);
            BindTexture(1, m_GBAAEdges.Texture);
            PostProcess::DrawFullscreenQuad();
            cur = dst.Texture;
            Renderer::GetStats().PostProcessPasses++;
        }
        else if (aa == AntiAliasingMode::SRAA && m_GeometryReady && Valid(PostProcess::GetShader("SRAAResolve")))
        {
            auto sraa = PostProcess::GetShader("SRAAResolve");
            RenderTarget& dst = internalPass();
            const uint32_t normals = GetSceneNormalTexture();
            sraa->Bind();
            sraa->SetInt("u_Color", 0);
            sraa->SetInt("u_Depth", 1);
            sraa->SetInt("u_Normal", 2);
            sraa->SetInt("u_SubNormal", 3);
            sraa->SetInt("u_SubDepth", 4);
            sraa->SetInt("u_HasNormal", normals ? 1 : 0);
            sraa->SetInt("u_Samples", 4);
            sraa->SetFloat("u_Near", m_FinalNear);
            sraa->SetFloat("u_Far", m_FinalFar);
            BindTexture(0, cur);
            BindTexture(1, GetSceneDepthTexture());
            BindTexture(2, normals);
            glBindTextureUnit(3, m_SRAANormalMS);
            glBindTextureUnit(4, m_SRAADepthMS);
            PostProcess::DrawFullscreenQuad();
            glBindTextureUnit(3, 0);
            glBindTextureUnit(4, 0);
            cur = dst.Texture;
            Renderer::GetStats().PostProcessPasses++;
        }
        else if (aa == AntiAliasingMode::DEAA)
        {
            auto deaa = PostProcess::GetShader("DEAA");
            if (Valid(deaa))
            {
                RenderTarget& dst = internalPass();
                deaa->Bind();
                deaa->SetInt("u_ScreenTexture", 0);
                deaa->SetFloat2("u_InverseScreenSize", invSize);
                BindTexture(0, cur);
                PostProcess::DrawFullscreenQuad();
                cur = dst.Texture;
                Renderer::GetStats().PostProcessPasses++;
            }
        }
        else if (Valid(fxaa) && (aa == AntiAliasingMode::FXAA || taa))
        {
            // FXAA: on the whole image. TAA + FXAA: on moving pixels and pixels without history. In the other temporal
            // methods only on the pixels whose history TAA rejected (newly disoccluded): there TAA's single frame stayed
            // stepped / wavy (the top and bottom edges of the wall in front when coming out from behind a wall)
            RenderTarget& dst = internalPass();
            fxaa->Bind();
            fxaa->SetInt("u_ScreenTexture", 0);
            fxaa->SetFloat2("u_InverseScreenSize", invSize);
            fxaa->SetInt("u_MotionMask", 1);
            fxaa->SetInt("u_UseMotionMask", taa ? 1 : 0);
            fxaa->SetInt("u_CameraStill", (taa && m_CameraStill) ? 1 : 0);
            fxaa->SetInt("u_RejectOnly", (taa && aa != AntiAliasingMode::TAA_FXAA) ? 1 : 0);
            BindTexture(0, cur);
            BindTexture(1, taa ? m_TAAState[m_HistoryIndex].Texture : 0);
            PostProcess::DrawFullscreenQuad();
            cur = dst.Texture;
            Renderer::GetStats().PostProcessPasses++;
        }

        auto rejectMix = PostProcess::GetShader("RejectMix");
        if (rejectOnlySpatial && cur != beforeSpatial && Valid(rejectMix))
        {
            RenderTarget& dst = internalPass();
            rejectMix->Bind();
            rejectMix->SetInt("u_Base", 0);
            rejectMix->SetInt("u_Processed", 1);
            rejectMix->SetInt("u_State", 2);
            BindTexture(0, beforeSpatial);
            BindTexture(1, cur);
            BindTexture(2, m_TAAState[m_HistoryIndex].Texture);
            PostProcess::DrawFullscreenQuad();
            cur = dst.Texture;
            Renderer::GetStats().PostProcessPasses++;
        }

        // 1b) Temporal stability in the single-frame methods: thin details blinking while walking are averaged with the
        // previous output
        auto stab = PostProcess::GetShader("Stabilize");
        if (m_StabilityActive && Valid(stab) && GetSceneDepthTexture())
        {
            const uint32_t si = 1 - m_StabIndex;
            RenderTarget& prevOut = m_StabHistory[m_StabIndex];
            RenderTarget& nextOut = m_StabHistory[si];
            EnsureTarget(prevOut, m_Width, m_Height, GL_RGBA16F);
            EnsureTarget(nextOut, m_Width, m_Height, GL_RGBA16F);
            EnsureTarget(m_StabState[m_StabIndex], m_Width, m_Height, GL_RGBA16F);
            EnsureTarget(m_StabState[si], m_Width, m_Height, GL_RGBA16F);
            if (!m_StabFramebuffer[si])
                glCreateFramebuffers(1, &m_StabFramebuffer[si]);
            const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
            glNamedFramebufferDrawBuffers(m_StabFramebuffer[si], 2, buffers);
            glNamedFramebufferTexture(m_StabFramebuffer[si], GL_COLOR_ATTACHMENT0, nextOut.Texture, 0);
            glNamedFramebufferTexture(m_StabFramebuffer[si], GL_COLOR_ATTACHMENT1, m_StabState[si].Texture, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, m_StabFramebuffer[si]);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            stab->Bind();
            stab->SetInt("u_Current", 0);
            stab->SetInt("u_History", 1);
            stab->SetInt("u_State", 2);
            stab->SetInt("u_Depth", 3);
            stab->SetInt("u_Velocity", 4);
            stab->SetInt("u_Reactive", 5);
            stab->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
            stab->SetInt("u_HasReactive", m_ReactiveUsed ? 1 : 0);
            stab->SetInt("u_HistoryValid", (m_StabValid && m_HasPrevViewProj) ? 1 : 0);
            {
                // 367: display-space fog difference (RunComposite)
                const bool fogDelta = m_FogDeltaValid && m_FogDelta.Texture && m_FogDelta.Width == m_Width && m_FogDelta.Height == m_Height;
                stab->SetInt("u_FogDelta", 6);
                stab->SetInt("u_HasFogDelta", fogDelta ? 1 : 0);
                BindTexture(6, fogDelta ? m_FogDelta.Texture : 0);
            }
            NoteTemporalStart(m_StabValid && m_HasPrevViewProj);
            stab->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
            stab->SetMat4("u_InvViewProj", m_StabInvViewProj);
            stab->SetMat4("u_PrevViewProj", m_PrevViewProj);
            stab->SetFloat2("u_Texel", invSize);
            // If the reactive mask cannot be written (MSAA), the screen rectangles of moving transparent objects / particles in
            // this and the previous frame: the layer turns itself off there (no trail after the muzzle flash disappears). The
            // extras merge into the last one
            {
                static std::vector<glm::vec4> s_StabRects;
                Renderer3D::GetMovingRects(this, s_StabRects);
                constexpr size_t kMaxRects = 32;
                if (s_StabRects.size() > kMaxRects)
                {
                    glm::vec4& last = s_StabRects[kMaxRects - 1];
                    for (size_t i = kMaxRects; i < s_StabRects.size(); ++i)
                    {
                        last.x = std::min(last.x, s_StabRects[i].x);
                        last.y = std::min(last.y, s_StabRects[i].y);
                        last.z = std::max(last.z, s_StabRects[i].z);
                        last.w = std::max(last.w, s_StabRects[i].w);
                    }
                    s_StabRects.resize(kMaxRects);
                }
                stab->SetInt("u_MovingCount", (int)s_StabRects.size());
                stab->SetFloat4Array("u_MovingRects", s_StabRects.data(), (uint32_t)s_StabRects.size());
            }
            // The shadow volumes of moving objects (world boxes + the sun direction): the shadow slides over a static surface,
            // and the layer turns itself off there (otherwise the shadow's edge became speckled and blotched)
            {
                static std::vector<glm::vec4> s_StabShadowBoxes;
                glm::vec3 towardSun(0.0f, 1.0f, 0.0f);
                if (!Renderer3D::GetMovingShadowBoxes(this, s_StabShadowBoxes, towardSun))
                    s_StabShadowBoxes.clear();
                MergeShadowBoxes(s_StabShadowBoxes, 32);
                stab->SetInt("u_ShadowBoxCount", (int)(s_StabShadowBoxes.size() / 2));
                stab->SetFloat3("u_TowardSun", towardSun);
                stab->SetFloat4Array("u_ShadowBoxes", s_StabShadowBoxes.data(), (uint32_t)s_StabShadowBoxes.size());
            }
            BindTexture(0, cur);
            BindTexture(1, prevOut.Texture);
            BindTexture(2, m_StabState[m_StabIndex].Texture);
            BindTexture(3, GetSceneDepthTexture());
            BindTexture(4, m_FinalHasVelocity ? m_Velocity.Texture : 0);
            BindTexture(5, m_ReactiveUsed ? m_Reactive.Texture : 0);
            PostProcess::DrawFullscreenQuad();
            Renderer::GetStats().PostProcessPasses++;
            cur = nextOut.Texture;
            m_StabIndex = si;
            m_StabValid = true;
        }

        // 2) Output: sharpening, supersampling downscale or upscaling (the upscaler in the Upscaling section)
        const UpscalerMode up = m_Upscaler;
        auto cas = PostProcess::GetShader("CAS");
        // CAS at native resolution: Sharpening > CAS or the unscaled (Render Scale 1) CAS upscaler
        const bool casNative = !resample && (m_CASSharpen || up == UpscalerMode::CAS) && Valid(cas);
        // FSR (RCAS) and CAS do their own sharpening: the TAA sharpness is not added
        const bool ownSharpen = casNative || (resample && (up == UpscalerMode::FSR1 || up == UpscalerMode::CAS));
        float sharpenAmount = ((taa && !ownSharpen) ? settings.TAASharpness : 0.0f) + ((settings.Sharpen && !m_CASSharpen) ? settings.SharpenAmount : 0.0f);
        // 363: with the effects off (debug view) only the temporal anti-aliasing's own sharpness stays
        if (m_PointUpscale)
            sharpenAmount = 0.0f;
        else if (!settings.Enabled)
            sharpenAmount = (m_DebugViewAA && taa && !ownSharpen) ? settings.TAASharpness : 0.0f;
        const float upSharp = std::clamp(settings.UpscaleSharpness, 0.0f, 1.0f);

        auto motion = PostProcess::GetShader("MotionVectors");
        // The shared input of the vendor upscalers (DLSS, XeSS) and FSR 2: full-screen motion vectors (internal resolution, uv, previous -
        // current)
        auto renderMotionVectors = [&]()
        {
            EnsureTarget(m_MotionVectors, m_Width, m_Height, GL_RG16F);
            glBindFramebuffer(GL_FRAMEBUFFER, m_MotionVectors.Framebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            motion->Bind();
            motion->SetInt("u_Depth", 0);
            motion->SetInt("u_Velocity", 1);
            motion->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
            motion->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
            motion->SetMat4("u_InvViewProj", m_FinalInvViewProj);
            motion->SetMat4("u_PrevViewProj", m_PrevViewProj);
            motion->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
            BindTexture(0, GetSceneDepthTexture());
            BindTexture(1, m_FinalHasVelocity ? m_Velocity.Texture : 0);
            PostProcess::DrawFullscreenQuad();
        };
        // The vendor upscaler's output (at the output resolution) -> copied into the output with
        // sharpening
        auto presentVendorOutput = [&](uint32_t texture, bool native)
        {
            // 310: DLAA / XeSS AA + NIS / FSR 1 / CAS: the vendor upscaler magnified, the chosen spatial upscaler does the sharpening
            const bool spatialSharpen = !native && (m_SpatialSharpener == UpscalerMode::NIS || m_SpatialSharpener == UpscalerMode::FSR1 ||
                                                    m_SpatialSharpener == UpscalerMode::CAS);
            if (spatialSharpen)
                texture = RunSpatialSharpener(texture, outW, outH, kNISSharpnessScaleTAAU * upSharp);
            toOutput();
            sharpen->Bind();
            sharpen->SetInt("u_ScreenTexture", 0);
            sharpen->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
            sharpen->SetFloat("u_Amount", std::min((native ? settings.TAASharpness : spatialSharpen ? 0.0f : 0.5f * upSharp) +
                                                   ((settings.Sharpen && !m_CASSharpen) ? settings.SharpenAmount : 0.0f), 1.0f));
            sharpen->SetInt("u_HasMotionState", 0);
            BindTexture(0, texture);
            PostProcess::DrawFullscreenQuad();
            Renderer::GetStats().PostProcessPasses += 2;
        };
        if (m_UseMetalFX && m_JitterActive && Valid(motion) && Valid(sharpen) && !(m_MetalFX && m_MetalFX->HasFailed()))
        {
            // Apple MetalFX (the Metal back end): the same inputs as FSR 2 -> the MetalFX temporal upscaler -> copied
            // into the output
            renderMotionVectors();
            EnsureTarget(m_MetalFXOutput, outW, outH, GL_RGBA8);
            if (!m_MetalFX)
                m_MetalFX = std::make_unique<MetalFXUpscaler>();
            MetalFXUpscaler::Params prm;
            prm.Color = cur;
            prm.Depth = GetSceneDepthTexture();
            prm.Motion = m_MotionVectors.Texture;
            prm.Output = m_MetalFXOutput.Texture;
            prm.RenderWidth = m_Width;
            prm.RenderHeight = m_Height;
            prm.DisplayWidth = outW;
            prm.DisplayHeight = outH;
            prm.JitterPixels = m_JitterNDC * 0.5f * glm::vec2((float)m_Width, (float)m_Height);
            prm.Reset = !m_MetalFXValid;
            NoteTemporalStart(m_MetalFXValid);
            if (m_MetalFX->Dispatch(prm))
            {
                m_MetalFXValid = true;
                presentVendorOutput(m_MetalFXOutput.Texture, false);
                return;
            }
        }
        if (m_UseXeSS && m_JitterActive && Valid(motion) && Valid(sharpen) && !(m_XeSS && m_XeSS->HasFailed()))
        {
            // Intel XeSS / XeSS AA (Windows): the same inputs as FSR 2 -> XeSS (at the output resolution) -> copied
            // into the output
            renderMotionVectors();
            EnsureTarget(m_XeSSOutput, outW, outH, GL_RGBA8);
            if (!m_XeSS)
                m_XeSS = std::make_unique<XeSSUpscaler>();
            XeSSUpscaler::Params prm;
            prm.Color = cur;
            prm.Depth = GetSceneDepthTexture();
            prm.Motion = m_MotionVectors.Texture;
            prm.Output = m_XeSSOutput.Texture;
            prm.RenderWidth = m_Width;
            prm.RenderHeight = m_Height;
            prm.DisplayWidth = outW;
            prm.DisplayHeight = outH;
            prm.JitterPixels = m_JitterNDC * 0.5f * glm::vec2((float)m_Width, (float)m_Height);
            prm.Quality = (int)settings.UpscaleQuality;
            const bool nativeXeSS = m_AAMode == AntiAliasingMode::XeSSAA && outW == m_Width && outH == m_Height;
            prm.Native = nativeXeSS;
            prm.Reset = !m_XeSSValid;
            NoteTemporalStart(m_XeSSValid);
            if (m_XeSS->Dispatch(prm))
            {
                m_XeSSValid = true;
                presentVendorOutput(m_XeSSOutput.Texture, nativeXeSS);
                return;
            }
        }
        if (m_UseDLSS && m_JitterActive && Valid(motion) && Valid(sharpen) && !(m_DLSS && m_DLSS->HasFailed()))
        {
            // NVIDIA DLSS / DLAA: the same motion vectors as FSR 2 (internal resolution) -> DLSS (at the output resolution) ->
            // copied into the output
            EnsureTarget(m_MotionVectors, m_Width, m_Height, GL_RG16F);
            glBindFramebuffer(GL_FRAMEBUFFER, m_MotionVectors.Framebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            motion->Bind();
            motion->SetInt("u_Depth", 0);
            motion->SetInt("u_Velocity", 1);
            motion->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
            motion->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
            motion->SetMat4("u_InvViewProj", m_FinalInvViewProj);
            motion->SetMat4("u_PrevViewProj", m_PrevViewProj);
            motion->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
            BindTexture(0, GetSceneDepthTexture());
            BindTexture(1, m_FinalHasVelocity ? m_Velocity.Texture : 0);
            PostProcess::DrawFullscreenQuad();
            EnsureTarget(m_DLSSOutput, outW, outH, GL_RGBA8);
            if (!m_DLSS)
                m_DLSS = std::make_unique<DLSSUpscaler>();
            DLSSUpscaler::Params prm;
            prm.Color = cur;
            prm.Depth = GetSceneDepthTexture();
            prm.Motion = m_MotionVectors.Texture;
            prm.Output = m_DLSSOutput.Texture;
            prm.RenderWidth = m_Width;
            prm.RenderHeight = m_Height;
            prm.DisplayWidth = outW;
            prm.DisplayHeight = outH;
            prm.JitterPixels = m_JitterNDC * 0.5f * glm::vec2((float)m_Width, (float)m_Height);
            prm.Quality = (int)settings.UpscaleQuality;
            const bool nativeDLSS = m_AAMode == AntiAliasingMode::DLAA && outW == m_Width && outH == m_Height;
            prm.Native = nativeDLSS;
            prm.Reset = !m_DLSSValid;
            NoteTemporalStart(m_DLSSValid);
            prm.FrameTimeMs = m_DeltaTime * 1000.0f;
            if (m_DLSS->Dispatch(prm))
            {
                m_DLSSValid = true;
                toOutput();
                sharpen->Bind();
                sharpen->SetInt("u_ScreenTexture", 0);
                sharpen->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                sharpen->SetFloat("u_Amount", std::min((nativeDLSS ? settings.TAASharpness : 0.5f * upSharp) +
                                                       ((settings.Sharpen && !m_CASSharpen) ? settings.SharpenAmount : 0.0f), 1.0f));
                sharpen->SetInt("u_HasMotionState", 0);
                BindTexture(0, m_DLSSOutput.Texture);
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses += 2;
                return;
            }
        }
        if (m_UseFSR2 && m_JitterActive && Valid(motion) && Valid(sharpen) && !(m_FSR2 && m_FSR2->HasFailed()))
        {
            // FSR 2: full-screen motion vectors (internal resolution) -> FSR 2 (the image at the output resolution) ->
            // copied into the output. FSR AA + a spatial upscaler: FSR 2 at the internal resolution (anti-aliasing), the
            // magnification in the spatial upscaler below
            const uint32_t fsrW = m_FSR2AtRenderRes ? m_Width : outW, fsrH = m_FSR2AtRenderRes ? m_Height : outH;
            EnsureTarget(m_MotionVectors, m_Width, m_Height, GL_RG16F);
            glBindFramebuffer(GL_FRAMEBUFFER, m_MotionVectors.Framebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            motion->Bind();
            motion->SetInt("u_Depth", 0);
            motion->SetInt("u_Velocity", 1);
            motion->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
            motion->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
            motion->SetMat4("u_InvViewProj", m_FinalInvViewProj);
            motion->SetMat4("u_PrevViewProj", m_PrevViewProj);
            motion->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
            BindTexture(0, GetSceneDepthTexture());
            BindTexture(1, m_FinalHasVelocity ? m_Velocity.Texture : 0);
            PostProcess::DrawFullscreenQuad();
            EnsureTarget(m_FSR2Output, fsrW, fsrH, GL_RGBA8);
            if (!m_FSR2)
                m_FSR2 = std::make_unique<FSR2Upscaler>();
            FSR2Upscaler::Params prm;
            prm.Color = cur;
            prm.ColorFormat = GL_RGBA8;
            prm.Depth = GetSceneDepthTexture();
            prm.DepthFormat = SceneDepth::Format();
            prm.Motion = m_MotionVectors.Texture;
            // 397 / 362: separate translucency: when FSR 2's output is shown directly (FSR AA at native resolution or magnifying to the output)
            // the particles are taken out of its input and laid over its output (RenderLDRSplit, ResolveLDRParticleLayer, TransientLight mode 6 /
            // 7). FSR 2 accumulated the smoke with its long still-camera history: the smoke came in late and its ghost stayed ~50 frames after it
            // was gone (the ceiling's tile lines under the bridge 4 % lighter after the shots, SSAA back at 99 % of its darkness)
            const bool fsrDirect = m_AAMode == AntiAliasingMode::FSRAA && fsrW == outW && fsrH == outH && cur == m_LDR.Texture;
            const bool fsrParticleSplit = fsrDirect && m_WantSeparateTranslucencyLDR && TranslucencyReady();
            const bool fsrReactiveUsed = fsrParticleSplit ? m_ReactiveBeforeUsed : m_ReactiveUsed;
            const uint32_t fsrReactiveMask = fsrParticleSplit ? m_ReactiveBeforeParticles.Texture : m_Reactive.Texture;
            // The reactive mask: particles / transparent moving objects + the shadow volumes of moving objects. The shadow slides
            // over a static surface (the same surface, zero velocity); FSR 2 kept the old shadow in the history and left its edge
            // speckled
            uint32_t fsrReactive = fsrReactiveUsed ? fsrReactiveMask : 0;
            auto fsrReactivePass = PostProcess::GetShader("FSR2Reactive");
            if (Valid(fsrReactivePass))
            {
                static std::vector<glm::vec4> s_FSRShadowBoxes;
                glm::vec3 towardSun(0.0f, 1.0f, 0.0f);
                if (!Renderer3D::GetMovingShadowBoxes(this, s_FSRShadowBoxes, towardSun))
                    s_FSRShadowBoxes.clear();
                MergeShadowBoxes(s_FSRShadowBoxes, 32);
                const uint32_t shadowMask = GetSceneShadowMaskTexture();
                const bool hasPrevShadow = shadowMask && m_FSR2PrevShadow.Texture && m_FSR2PrevShadow.Width == m_Width && m_FSR2PrevShadow.Height == m_Height;
                const bool shadowReactive = !s_FSRShadowBoxes.empty() && hasPrevShadow;
                if (shadowReactive || m_FinalHasVelocity)
                {
                    EnsureTarget(m_FSR2Reactive, m_Width, m_Height, GL_R8);
                    glBindFramebuffer(GL_FRAMEBUFFER, m_FSR2Reactive.Framebuffer);
                    glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
                    fsrReactivePass->Bind();
                    fsrReactivePass->SetInt("u_Depth", 0);
                    fsrReactivePass->SetInt("u_Reactive", 1);
                    fsrReactivePass->SetInt("u_Shadow", 2);
                    fsrReactivePass->SetInt("u_PrevShadow", 3);
                    fsrReactivePass->SetInt("u_Motion", 4);
                    fsrReactivePass->SetInt("u_HasPrevShadow", shadowReactive ? 1 : 0);
                    fsrReactivePass->SetInt("u_Velocity", 5);
                    fsrReactivePass->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
                    fsrReactivePass->SetInt("u_HasReactive", fsrReactiveUsed ? 1 : 0);
                    fsrReactivePass->SetMat4("u_InvViewProj", m_FinalInvViewProj);
                    fsrReactivePass->SetInt("u_ShadowBoxCount", shadowReactive ? (int)(s_FSRShadowBoxes.size() / 2) : 0);
                    fsrReactivePass->SetFloat3("u_TowardSun", towardSun);
                    fsrReactivePass->SetFloat4Array("u_ShadowBoxes", s_FSRShadowBoxes.data(), (uint32_t)s_FSRShadowBoxes.size());
                    BindTexture(0, GetSceneDepthTexture());
                    BindTexture(1, fsrReactiveUsed ? fsrReactiveMask : 0);
                    BindTexture(2, shadowMask);
                    BindTexture(3, m_FSR2PrevShadow.Texture);
                    BindTexture(4, m_MotionVectors.Texture);
                    BindTexture(5, m_FinalHasVelocity ? m_Velocity.Texture : 0);
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                    fsrReactive = m_FSR2Reactive.Texture;
                }
                // This frame's sun shadow for the next frame
                if (shadowMask)
                {
                    EnsureTarget(m_FSR2PrevShadow, m_Width, m_Height, GL_R8);
                    glCopyImageSubData(shadowMask, GL_TEXTURE_2D, 0, 0, 0, 0, m_FSR2PrevShadow.Texture, GL_TEXTURE_2D, 0, 0, 0, 0,
                                       (GLsizei)m_Width, (GLsizei)m_Height, 1);
                }
            }
            prm.Reactive = fsrReactive;
            if (Renderer3D::GetBackgroundImage() && Valid(fsrReactivePass))
            {
                EnsureTarget(m_FSR2Composition, m_Width, m_Height, GL_R8);
                glBindFramebuffer(GL_FRAMEBUFFER, m_FSR2Composition.Framebuffer);
                glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
                fsrReactivePass->Bind();
                fsrReactivePass->SetInt("u_Depth", 0);
                fsrReactivePass->SetInt("u_BackgroundOnly", 1);
                BindTexture(0, GetSceneDepthTexture());
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses++;
                fsrReactivePass->SetInt("u_BackgroundOnly", 0);
                prm.Composition = m_FSR2Composition.Texture;
            }
            // FSR AA (native resolution): RCAS sharpened the thin lines in the accumulated image (the wall grid, a distant edge)
            // into dots / speckles; at native resolution the sharpness is the same as TAA's (TAA Sharpness + the increase while
            // moving)
            const bool nativeFSR = m_AAMode == AntiAliasingMode::FSRAA && fsrW == m_Width && fsrH == m_Height;
            // 354: at native resolution while the camera is still, FSR 2's history weight is high and thin detail is clipped only by the variance
            // box: the muzzle flash light went into the history and stayed white on the lines of the ceiling tiles for ~1.5 seconds. On a light
            // change lasting at most 6 frames FSR 2's accumulation pass freezes the history and shows the image as before (ffx_fsr2_accumulate.h;
            // as in native TAA / TAAU); objects moving with their own velocity (FSR2FreezeMask.cqsh) take the normal path
            // 354: the short light change (the point light of the muzzle flash) is removed from FSR 2's input: its contribution is found from the
            // G-buffer with the forward shader's BRDF (TransientLight.cqsh), and Composite runs once more with the unlit HDR; this frame's lit /
            // unlit LDR difference is added to FSR 2's output. The history never sees the flash frame: while the camera wobbled with the recoil
            // too (the pixels are moving, the freeze below does not apply to them) the ceiling's tile lines stayed white for a second and a half.
            // With FSR AA (at native resolution or while FSR 2 magnifies to the output resolution; its output is shown directly) and while there
            // is a G-buffer (normal, albedo)
            bool transientSplit = false;
            uint32_t fsrInput = cur;
            {
                auto transientPass = PostProcess::GetShader("TransientLight");
                // 362: FSR AA + an upscaler (FSR 2 magnifies to the output resolution) too: when the flash frame entered FSR 2, the ceiling's black
                // tile lines looked thick / double / stair-stepped in that frame and stayed faint in the following frames. The difference is added
                // magnified bilinearly (below)
                const bool lightSplit = fsrDirect && m_HasAlbedo && m_LitScene && Valid(transientPass) && GetSceneNormalTexture() && GetSceneAlbedoTexture();
                if ((lightSplit || fsrParticleSplit) && RenderLDRSplit(settings, m_FSR2Valid, lightSplit))
                {
                    fsrInput = m_LDRUnlit.Texture;
                    transientSplit = true;
                }
            }
            prm.Color = fsrInput;
            bool fsrFreeze = false;
            // 397: when FSR 2 magnifies (FSR AA + an upscaler) particles (the reactive mask) freeze the history of the still pixels under
            // them: the smoke cut the accumulation and the locks of the gaps between the cubes, and they had not come back 40 frames after a
            // shot (0.77 -> 0.63-0.67 of SSAA's darkness, 0.72 at the end; now 0.69-0.76, 0.77). At native resolution the fade was small
            // (0.81 -> 0.79) and the freeze made the frames under the smoke jumpier (the output follows each jittered frame from the same
            // kept history): not there
            const bool fsrParticleFreeze = !nativeFSR && fsrReactiveUsed && m_FSR2Valid && m_HasPrevViewProj;
            bool fsrParticles = false;
            m_FSR2LightingState = -1;
            {
                const bool lightingChanged = nativeFSR && Renderer3D::ConsumeLightingChange(this);
                if (nativeFSR)
                {
                    m_FSR2LightingState = lightingChanged ? 1 : 0;
                    m_FSR2LightChangeFrames = lightingChanged ? m_FSR2LightChangeFrames + 1 : 0;
                }
                auto freezeMask = PostProcess::GetShader("FSR2FreezeMask");
                const bool lightFreeze = lightingChanged && m_FSR2LightChangeFrames <= 6 && m_FSR2Valid && m_HasPrevViewProj;
                if ((lightFreeze || fsrParticleFreeze) && Valid(freezeMask))
                {
                    EnsureTarget(m_FSR2FreezeMask, m_Width, m_Height, GL_R8);
                    glBindFramebuffer(GL_FRAMEBUFFER, m_FSR2FreezeMask.Framebuffer);
                    glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
                    freezeMask->Bind();
                    freezeMask->SetInt("u_Velocity", 4);
                    freezeMask->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
                    freezeMask->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
                    BindTexture(4, m_FinalHasVelocity ? m_Velocity.Texture : 0);
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                    fsrFreeze = lightFreeze;
                    fsrParticles = fsrParticleFreeze;
                }
            }
            prm.Output = m_FSR2Output.Texture;
            prm.OutputFormat = GL_RGBA8;
            prm.RenderWidth = m_Width;
            prm.RenderHeight = m_Height;
            prm.DisplayWidth = fsrW;
            prm.DisplayHeight = fsrH;
            prm.JitterPixels = m_JitterNDC * 0.5f * glm::vec2((float)m_Width, (float)m_Height);
            prm.Near = m_FinalNear;
            prm.Far = m_FinalFar;
            prm.FovY = m_FinalFovY;
            prm.FrameTimeMs = m_DeltaTime * 1000.0f;
            prm.Reset = !m_FSR2Valid;
            NoteTemporalStart(m_FSR2Valid);
            // 310: FSR AA + a spatial upscaler: FSR 2 magnifies and sharpens with its own RCAS (like Unreal's FSR plug-in); NIS / CAS is not
            // added on top: NIS's sharpening was worse than RCAS at every scale (at 0.25 sharpness detail 76 / 58 / 62 %, the gaps between the
            // cubes 0.180 / 0.167, a still image 0.083 %; RCAS 84 / 67 / 72 %, 0.176 / 0.162, 0.081 %; the old FSR AA + NIS 74 / 61 / 65 %,
            // 0.198 / 0.173, 0.101 %)
            prm.Sharpen = !nativeFSR && upSharp > 0.0f;
            prm.Sharpness = FSRMotionSharpness(upSharp);
            FSR2GL::SetRcasInterior(prm.Sharpen ? std::min(1.0f, upSharp + kFSRMotionSharpnessAddInterior * m_FSRNisMotion) : 0.0f);
            // Liste 1 item 3: the motion part of the sharpness stays off the geometric edges (ffx_fsr2_rcas.h)
            prm.SharpnessEdge = upSharp;
            // 399: the exact depth (TAAU's object, at display resolution) for FSR 2's edges; the opaque draws are recorded for it from the
            // next frame. Rendered every frame: reusing it while the camera stood still (as TAAU does) left the first frame after a
            // mouse-wheel zoom in the Viewport with the pyramid missing
            m_WantDepthReplayTAAU = true;
            {
                auto& exact = m_TAAUExact[0];
                if (!exact)
                    exact = std::make_unique<ExactDepth>(4);
                m_FSR2ExactValid = exact->Render(this, m_FinalViewProj, m_FinalProjection, fsrW, fsrH, true);
                // TAAU's bookkeeping no longer describes this object
                m_TAAUExactValid[0] = false;
                m_TAAUExactSig = 0;
                const glm::vec2 projZ = ExactDepth::ProjZ(m_FinalProjection);
                FSR2GL::SetExactEdge(m_FSR2ExactValid ? exact->RangeTexture() : 0, exact->ShareTexture(), exact->WideTexture(), projZ.x, projZ.y);
            }
            FSR2GL::SetLightingFreeze(fsrFreeze, m_FSR2FreezeMask.Texture, fsrParticles);
            // 366: the sky is not sharpened in RCAS, it accumulates with a wide filter and a column-independent weight while the
            // camera moves
            FSR2GL::SetSkyDepth(GetSceneDepthTexture(), !m_CameraStill && !m_CameraNearlyStill);
            // 367: the history gets this frame's change from the previous camera's distance fog (RunComposite)
            FSR2GL::SetFogDelta((m_FogDeltaValid && m_FogDelta.Texture && m_FogDelta.Width == m_Width && m_FogDelta.Height == m_Height) ? m_FogDelta.Texture : 0);
            // 369: the history's share falls where the image is magnified (zoom); camera matrices for the accumulation pass
            const bool fsrMagnify = !m_CameraStill && m_HasPrevViewProj;
            float fsrProjScale = 1.0f;
            if (fsrMagnify)
            {
                const auto focalOf = [](const glm::mat4& m)
                {
                    const float w = glm::length(glm::vec3(m[0][3], m[1][3], m[2][3]));
                    return w > 1e-8f ? glm::length(glm::vec3(m[0][1], m[1][1], m[2][1])) / w : 0.0f;
                };
                const float focalPrev = focalOf(m_PrevViewProj), focalNow = focalOf(m_FinalViewProj);
                fsrProjScale = (focalPrev > 1e-6f && focalNow > 1e-6f) ? focalNow / focalPrev : 1.0f;
            }
            FSR2GL::SetMagnify(fsrMagnify ? glm::value_ptr(m_FinalInvViewProj) : nullptr, fsrMagnify ? glm::value_ptr(m_PrevViewProj) : nullptr, fsrProjScale);
            const bool fsrDispatched = m_FSR2->Dispatch(prm);
            FSR2GL::SetMagnify(nullptr, nullptr, 1.0f);
            FSR2GL::SetExactEdge(0, 0, 0, 0.0f, 0.0f);
            FSR2GL::SetRcasInterior(0.0f);
            FSR2GL::SetFogDelta(0);
            FSR2GL::SetSkyDepth(0, false);
            FSR2GL::SetLightingFreeze(false, 0);
            if (fsrDispatched)
            {
                m_FSR2Valid = true;
                // 260: with FSR AA, while the camera was still, thin gaps (between the cubes) blinked because of the jitter (FSR 2 took the
                // depth change in the gap for a disoccluded surface and dropped the history). A temporal mean of the FSR output on static
                // pixels with a depth discontinuity; moving or really changing pixels pass untouched (FSR2Hold.cqsh). While the camera moves
                // the pass only renews the state
                // In FSR 2 upscaling too (TAA + FSR 2, 288): while magnifying from the internal resolution, the stair steps and ground lines
                // jumped by 10-15 levels with the 18-frame jitter cycle (>8 levels 0.98 % on a still image, TAAU 0.03 %)
                // 285: FSR AA + a spatial upscaler (NIS / FSR 1 / CAS ...): the holder runs not at the internal resolution but at the output
                // resolution after the magnification. NIS's sharpening and the FXAA after it (the edge mask from this frame's jittered depth)
                // magnified again the small wobble that passed the holder: while the camera was still the gaps between the blue cubes whitened
                // and faded (pixels changing by more than 8 levels in the pyramid region 0.59 %, native FSR AA 0.016 %)
                const bool spatialAfter = (fsrW != outW || fsrH != outH) && up != UpscalerMode::SGSR2 && up != UpscalerMode::TAAU;
                uint32_t fsrResult = spatialAfter ? m_FSR2Output.Texture
                                                  : RunStillHold(1, m_FSR2Output.Texture, fsrW, fsrH, fsrReactive, m_MotionVectors.Texture,
                                                                 m_CameraStill || m_CameraNearlyStill, prm.Reset);
                auto transientPass = PostProcess::GetShader("TransientLight");
                if (transientSplit && !spatialAfter && Valid(transientPass))
                {
                    // 354: the shown image = FSR 2's unlit output + this frame's lit / unlit LDR difference
                    EnsureTarget(m_FSR2Display, fsrW, fsrH, GL_RGBA8);
                    glBindFramebuffer(GL_FRAMEBUFFER, m_FSR2Display.Framebuffer);
                    glViewport(0, 0, (GLsizei)fsrW, (GLsizei)fsrH);
                    transientPass->Bind();
                    // 397: with the particles split off, their resolved layer (mode 5; it holds the short light change too): modes 6 / 7
                    const uint32_t layer = ResolveLDRParticleLayer(cur);
                    glBindFramebuffer(GL_FRAMEBUFFER, m_FSR2Display.Framebuffer);
                    glViewport(0, 0, (GLsizei)fsrW, (GLsizei)fsrH);
                    transientPass->Bind();
                    const bool sameRes = fsrW == m_Width && fsrH == m_Height;
                    transientPass->SetInt("u_Mode", layer ? (sameRes ? 6 : 7) : (sameRes ? 1 : 2));   // 2 / 7: magnified from the internal resolution
                    transientPass->SetInt("u_Scene", 0);
                    transientPass->SetInt("u_Lit", 1);
                    transientPass->SetInt("u_Unlit", 2);
                    transientPass->SetInt("u_Transmittance", 3);
                    transientPass->SetInt("u_HasTransmittance", 0);
                    transientPass->SetInt("u_Layer", 4);
                    ClearTextureUnits({ 3, 5 });   // u_Transmittance (u_HasTransmittance 0) / u_Depth
                    BindTexture(0, fsrResult);
                    BindTexture(1, cur);
                    BindTexture(2, m_LDRUnlit.Texture);
                    BindTexture(4, layer);
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                    fsrResult = m_FSR2Display.Texture;
                }
                if (fsrW != outW || fsrH != outH)
                {
                    // FSR AA + a spatial upscaler: the anti-aliased internal resolution image is magnified below (NIS / FSR 1 / CAS
                    // ...)
                    cur = fsrResult;
                    if (spatialAfter)
                    {
                        holdAfterSpatial = true;
                        holdReactive = fsrReactive;
                        holdMotion = m_MotionVectors.Texture;
                        holdStill = m_CameraStill || m_CameraNearlyStill;
                        holdReset = prm.Reset;
                    }
                    Renderer::GetStats().PostProcessPasses++;
                    goto spatialUpscale;
                }
                toOutput();
                sharpen->Bind();
                sharpen->SetInt("u_ScreenTexture", 0);
                sharpen->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                // With FSR AA no TAA Sharpness is added to a still image (288): FSR 2's own output is sharper than SSAA (ground texture detail 132
                // %, TAA 115 %); the sharpness added on top showed the stairs' texture lines double / grainy (139 %). The increase while moving
                // stays
                sharpen->SetFloat("u_Amount", std::min((settings.Sharpen && !m_CASSharpen) ? settings.SharpenAmount : 0.0f, 1.0f));
                sharpen->SetInt("u_HasMotionState", (nativeFSR && !m_CameraStill) ? 2 : 0);
                sharpen->SetFloat("u_MotionAmount", kTAAMotionSharpen);
                // 366: as in native TAA, a pixel that is only sky is not sharpened (FSR 2 at native resolution: the scene depth has the
                // same size as the output). The motion sharpening magnified FSR 2's slight column-by-column wobble and left a vertical comb
                // pattern in the sky the pyramid uncovered while running sideways
                const uint32_t fsrSkyDepth = nativeFSR ? GetSceneDepthTexture() : 0;
                sharpen->SetInt("u_SkyMode", fsrSkyDepth ? 2 : 0);
                sharpen->SetInt("u_SkyRange", 4);
                BindTexture(4, fsrSkyDepth);
                BindTexture(0, fsrResult);
                PostProcess::DrawFullscreenQuad();
                BindTexture(4, 0);
                sharpen->SetInt("u_SkyMode", 0);
                sharpen->SetInt("u_HasMotionState", 0);
                Renderer::GetStats().PostProcessPasses += 2;
                return;
            }
        }

        spatialUpscale:
        if (holdAfterSpatial)
        {
            EnsureTarget(m_SpatialHold, outW, outH, GL_RGBA8);
            outFBO = m_SpatialHold.Framebuffer;
            outVP[0] = outVP[1] = 0;
            outVP[2] = (int)outW;
            outVP[3] = (int)outH;
            outOrigin = glm::vec2(0.0f);
        }
        auto sgsrConvert = PostProcess::GetShader("SGSR2_Convert");
        auto sgsrUpscale = PostProcess::GetShader("SGSR2_Upscale");
        if (up == UpscalerMode::SGSR2 && m_JitterActive && Valid(sgsrConvert) && Valid(sgsrUpscale) && Valid(sharpen))
        {
            // Snapdragon GSR 2 (2 passes, fragment shaders): Convert does motion + depth clipping at the internal resolution,
            // Upscale does the upscaling + history at the output resolution; then into the output with sharpening, like TAAU
            const glm::vec2 renderSize((float)m_Width, (float)m_Height), outputSize((float)outW, (float)outH);
            m_SGSR2StillFrames = m_CameraStill ? m_SGSR2StillFrames + 1 : 0;
            EnsureTarget(m_SGSR2Motion, m_Width, m_Height, GL_RGBA16F);
            glBindFramebuffer(GL_FRAMEBUFFER, m_SGSR2Motion.Framebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            sgsrConvert->Bind();
            sgsrConvert->SetInt("u_Depth", 0);
            sgsrConvert->SetInt("u_Velocity", 1);
            sgsrConvert->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
            sgsrConvert->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
            sgsrConvert->SetMat4("u_InvViewProj", m_FinalInvViewProj);
            sgsrConvert->SetMat4("u_PrevViewProj", m_PrevViewProj);
            sgsrConvert->SetFloat2("u_RenderSize", renderSize);
            sgsrConvert->SetFloat2("u_RenderSizeRcp", 1.0f / renderSize);
            sgsrConvert->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
            sgsrConvert->SetFloat("u_CameraFovAngleHor", std::tan(m_FinalFovY * 0.5f) * renderSize.x / renderSize.y);
            BindTexture(0, GetSceneDepthTexture());
            BindTexture(1, m_FinalHasVelocity ? m_Velocity.Texture : 0);
            PostProcess::DrawFullscreenQuad();

            const int ni = 1 - m_SGSR2Index;
            EnsureTarget(m_SGSR2History[0], outW, outH, GL_RGBA16F);
            EnsureTarget(m_SGSR2History[1], outW, outH, GL_RGBA16F);
            const bool historyOk = m_SGSR2Valid && m_HasPrevViewProj && m_SGSR2History[m_SGSR2Index].Width == outW && m_SGSR2History[m_SGSR2Index].Height == outH;
            NoteTemporalStart(historyOk);
            glBindFramebuffer(GL_FRAMEBUFFER, m_SGSR2History[ni].Framebuffer);
            glViewport(0, 0, (GLsizei)outW, (GLsizei)outH);
            sgsrUpscale->Bind();
            sgsrUpscale->SetInt("u_PrevOutput", 0);
            sgsrUpscale->SetInt("u_MotionDepthClipAlphaBuffer", 1);
            sgsrUpscale->SetInt("u_InputColor", 2);
            sgsrUpscale->SetFloat2("u_RenderSize", renderSize);
            sgsrUpscale->SetFloat2("u_OutputSize", outputSize);
            sgsrUpscale->SetFloat2("u_RenderSizeRcp", 1.0f / renderSize);
            sgsrUpscale->SetFloat2("u_JitterOffset", m_JitterNDC * 0.5f * renderSize);
            // The values in Qualcomm's sample: the cube of the output / internal width and area ratio
            // (at most 20)
            const float areaRatio = (outputSize.x * outputSize.y) / std::max(1.0f, renderSize.x * renderSize.y);
            sgsrUpscale->SetFloat2("u_ScaleRatio", glm::vec2(outputSize.x / renderSize.x, std::min(20.0f, areaRatio * areaRatio * areaRatio)));
            sgsrUpscale->SetFloat("u_MinLerpContribution", m_SGSR2StillFrames > 5 ? 0.3f : 0.0f);
            sgsrUpscale->SetFloat("u_Reset", historyOk ? 0.0f : 1.0f);
            {
                // 367: display-space fog difference of this frame's internal samples (RunComposite)
                const bool fogDelta = m_FogDeltaValid && m_FogDelta.Texture && m_FogDelta.Width == m_Width && m_FogDelta.Height == m_Height;
                sgsrUpscale->SetInt("u_FogDelta", 3);
                sgsrUpscale->SetInt("u_HasFogDelta", fogDelta ? 1 : 0);
                BindTexture(3, fogDelta ? m_FogDelta.Texture : 0);
            }
            BindTexture(0, m_SGSR2History[m_SGSR2Index].Texture);
            BindTexture(1, m_SGSR2Motion.Texture);
            BindTexture(2, cur);
            PostProcess::DrawFullscreenQuad();
            m_SGSR2Index = ni;
            m_SGSR2Valid = true;
            // 288: while the camera was still SGSR 2 moved the cube silhouettes and the stairs with the jitter cycle (>8 levels 0.87 %,
            // TAAU 0.03 %); the holder from FSR 2 (no motion vectors: only while the camera is fully still)
            // Particle / transparent motion (smoke, a bullet trail) from the reactive mask: no averaging there
            const uint32_t sgsrResult = RunStillHold(2, m_SGSR2History[ni].Texture, outW, outH, m_ReactiveUsed ? m_Reactive.Texture : 0, 0, m_CameraStill, !historyOk);

            toOutput();
            sharpen->Bind();
            sharpen->SetInt("u_ScreenTexture", 0);
            sharpen->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
            sharpen->SetFloat("u_Amount", std::min(0.5f * upSharp + ((settings.Sharpen && !m_CASSharpen) ? settings.SharpenAmount : 0.0f), 1.0f));
            sharpen->SetInt("u_HasMotionState", m_CameraStill ? 0 : 2);
            sharpen->SetFloat("u_MotionAmount", kTAAMotionSharpen);
            BindTexture(0, sgsrResult);
            PostProcess::DrawFullscreenQuad();
            sharpen->SetInt("u_HasMotionState", 0);
            Renderer::GetStats().PostProcessPasses += 3;
            return;
        }

        auto taau = PostProcess::GetShader("TAAU");
        if (up == UpscalerMode::TAAU && m_JitterActive && Valid(taau) && Valid(sharpen))
        {
            // TAAU: the jittered frame at the internal resolution + the history at the output resolution -> the new history, then
            // into the output with sharpening
            const int ni = 1 - m_TAAUIndex;
            // RGBA32F: the alpha channel carries the accumulated weight (in 0.5 steps, at most the phase count) + the flicker counter as
            // an integer; RGBA16F could not hold integers above 2048 (the accumulation limit was 15.5)
            // 386: if the view was only resized (Maximize On Play) the history is not dropped: it is scaled bilinearly to the new output
            // size, and the state channel counts as young this frame (u_HistoryCarry). The history used to be dropped and the view
            // redrawn 15 times in the same frame
            bool taauCarry = false;
            if (m_TAAUCarryPending)
            {
                m_TAAUCarryPending = false;
                RenderTarget& carried = m_TAAUHistory[m_TAAUIndex];
                // Carried only if the output size changed (Maximize On Play); if the internal resolution changed with the same output (AA /
                // scale): from scratch as before
                if (!(carried.Width != outW || carried.Height != outH))
                    m_TAAUValid = false;
                else if (m_TAAUValid && carried.Texture && carried.Framebuffer)
                {
                    RenderTarget old = carried;
                    carried = RenderTarget{};
                    EnsureTarget(carried, outW, outH, GL_RGBA32F);
                    glBlitNamedFramebuffer(old.Framebuffer, carried.Framebuffer, 0, 0, (GLint)old.Width, (GLint)old.Height, 0, 0, (GLint)outW, (GLint)outH,
                                           GL_COLOR_BUFFER_BIT, GL_LINEAR);
                    DestroyTarget(old);
                    taauCarry = true;
                }
            }
            EnsureTarget(m_TAAUHistory[0], outW, outH, GL_RGBA32F);
            EnsureTarget(m_TAAUHistory[1], outW, outH, GL_RGBA32F);
            const bool historyValid = m_TAAUValid && m_HasPrevViewProj && m_TAAUHistory[m_TAAUIndex].Width == outW && m_TAAUHistory[m_TAAUIndex].Height == outH;
            // r.TAADebug: the pixel's history path into the second target (as in TAA), only shown
            const bool taauDebug = ConsoleSystem::Overrides().TAADebug == 1;
            // 338: a point / spot light's power changed this frame (a muzzle flash). A short change lasting at most 6 frames is not
            // written into the history (like native TAA): the shown image goes into a separate target (the flash only there), and the
            // history stays as it was before the light
            const bool lightingChanged = Renderer3D::ConsumeLightingChange(this);
            m_TAAULightingChanged = lightingChanged;
            m_LightChangeFrames = lightingChanged ? m_LightChangeFrames + 1 : 0;
            const bool lightingShort = lightingChanged && m_LightChangeFrames <= 6 && historyValid;
            // 338 / 354: the short light change (the point light of the muzzle flash) is removed from TAAU's input (as in FSR AA,
            // RenderTransientSplit), and this frame's lit / unlit difference is added to what is shown (below). TAAU's light freeze kept the
            // history only on still pixels: when the camera wobbled with the recoil the pixels counted as moving and the flash frame went into
            // the history, and the tile lines of the ceiling under the bridge stayed white for half a second
            // If the input is not the raw frame (FXAA / SMAA with Temporal Stability anti-alias first) the difference is removed from it (mode 3)
            // 397: the particles likewise (separate translucency, RenderLDRSplit): TAAU accumulates the scene without them and they are laid over
            // the shown image with their transmittance. The history used to be kept under the smoke and the smoke shown on top of it
            const uint32_t taauLit = m_LDR.Texture;
            const bool taauLightSplit = m_HasAlbedo && m_LitScene && GetSceneNormalTexture() && GetSceneAlbedoTexture();
            m_LightChangesSplit = taauLightSplit;
            const bool taauSplit = (taauLightSplit || (m_WantSeparateTranslucencyLDR && TranslucencyReady()))
                                   && RenderLDRSplit(settings, historyValid, taauLightSplit);
            const bool taauParticleSplit = taauSplit && m_LDRSplitParticles;
            // Liste 1 item 13: the light freeze only where the short light change could not be taken out of TAAU's input. With the split the
            // input already has no flash: the freeze kept the history and showed it plus this frame's low-frequency difference from it, which in
            // a still image is only the internal resolution's jittered aliasing; the gaps between the cubes swung lighter / darker frame by frame
            // during a shot (tnis_fire_gap_blink's frames 45-49: 1.022 0.968 1.044 0.987 of SSAA's darkness)
            const bool lightingFreeze = lightingShort && !(taauSplit && taauLightSplit);
            // Liste 1 items 2, 4, 11: for some frames after a change of the light no line of the history is kept beyond this frame's colours (TAAUFragment.glsl, ClampButLines).
            // Not for a lamp's change that was taken out of the input: it would make the lines pale for eight frames after every shot
            constexpr int kClipAfterLightChange = 8;
            const bool sceneLightChanged = Renderer3D::ConsumeSceneLightChange(this);
            m_TAAULightAge = sceneLightChanged || (lightingChanged && !(taauSplit && taauLightSplit)) ? 0 : std::min(m_TAAULightAge + 1, kClipAfterLightChange);
            const bool taauReactiveUsed = taauParticleSplit ? m_ReactiveBeforeUsed : m_ReactiveUsed;
            const uint32_t taauReactiveMask = taauParticleSplit ? m_ReactiveBeforeParticles.Texture : m_Reactive.Texture;
            // 349: with particles too the shown colour is written into a separate target (the history of the surface under the
            // particle is kept, TAAU.cqsh); with the particles split off only for the coverage drawn before them (water, transparent meshes)
            const bool particleFreeze = taauReactiveUsed && historyValid;
            // (The debug view shows its own target: the display target is not bound then)
            const bool separateDisplay = !taauDebug && (lightingFreeze || particleFreeze);
            uint32_t taauInput = taauSplit ? m_LDRUnlit.Texture : cur;
            if (taauSplit && cur != m_LDR.Texture)
            {
                auto transientSub = PostProcess::GetShader("TransientLight");
                if (Valid(transientSub))
                {
                    EnsureTarget(m_TAAUTransientInput, m_LDR.Width, m_LDR.Height, GL_RGBA8);
                    glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUTransientInput.Framebuffer);
                    glViewport(0, 0, (GLsizei)m_LDR.Width, (GLsizei)m_LDR.Height);
                    transientSub->Bind();
                    transientSub->SetInt("u_Mode", 3);
                    transientSub->SetInt("u_Scene", 0);
                    transientSub->SetInt("u_Lit", 1);
                    transientSub->SetInt("u_Unlit", 2);
                    ClearTextureUnits({ 3, 4, 5 });   // u_Transmittance / u_Layer / u_Depth (not read by mode 3)
                    BindTexture(0, cur);
                    BindTexture(1, m_LDR.Texture);
                    BindTexture(2, m_LDRUnlit.Texture);
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                    taauInput = m_TAAUTransientInput.Texture;
                }
            }
            // The extra targets are set up before the bindings (CreateTarget binds its own framebuffer and texture: set up
            // afterwards, TAAU drew into the wrong target with the wrong textures on the first frozen frame and left the image
            // black)
            // The debug view binds the display slot too (below the debug slot: TAAU's draw buffers have no empty slot, see the draw)
            if (separateDisplay || taauDebug)
                EnsureTarget(m_TAAUDisplay, outW, outH, GL_RGBA16F);
            if (taauDebug)
                EnsureTarget(m_TAADebug, outW, outH, GL_RGBA16F);
            // 334: the exact depth (this frame's opaque draws without jitter, at 3 times the output resolution; ExactDepth). If the output pixel's own surface coincided with no internal sample this
            // frame (the thin sky strip under the bridge, the gaps between cubes) and the previous frame's exact depth shows that the history came from the same surface, the history is not clipped
            // (TAAU.cqsh). The draws are recorded on the next frame too. On the first frame of motion, if the previous frame's exact depth is invalid it is drawn with the previous matrix too (the
            // objects at their places this frame; the pixel of an object moving with its own velocity does not use it)
            m_WantDepthReplayTAAU = true;
            for (auto& e : m_TAAUExact)
                if (!e)
                    e = std::make_unique<ExactDepth>(4);
            m_FSR2ExactValid = false;   // 399: m_TAAUExact[0] is TAAU's again
            // 314 / 330: used while the camera is still too (the accumulation of edge pixels). If the view-projection and the recorded draws
            // (the signature) are the same as the last drawn exact depth, it is not redrawn: the previous and this frame's exact depth are
            // the same texture
            static std::vector<ExactDepthDraw> s_ExactDraws;
            const uint64_t exactSig = GetExactDepthDraws(this, m_CameraStill ? &s_ExactDraws : nullptr);
            const ExactDepth* exactLast = m_TAAUExact[m_TAAUExactIndex].get();
            const bool exactReuse = m_CameraStill && exactSig != 0 && exactSig == m_TAAUExactSig && m_TAAUExactValid[m_TAAUExactIndex] && historyValid
                                    && exactLast && exactLast->Width() == outW && exactLast->Height() == outH && m_TAAUExactViewProj == m_FinalViewProj;
            const int exactNow = exactReuse ? m_TAAUExactIndex : (m_TAAUExactIndex ^ 1);
            if (!exactReuse)
            {
                m_TAAUExactValid[exactNow] = m_TAAUExact[exactNow]->Render(this, m_FinalViewProj, m_FinalProjection, outW, outH, true, true, nullptr,
                                                                                   m_CameraStill && exactSig != 0 ? &s_ExactDraws : nullptr);
                m_TAAUExactSig = m_TAAUExactValid[exactNow] ? exactSig : 0;
                m_TAAUExactViewProj = m_FinalViewProj;
                if (m_TAAUExactValid[exactNow] && !m_TAAUExactValid[m_TAAUExactIndex] && historyValid && m_HasPrevViewProj)
                    m_TAAUExactValid[m_TAAUExactIndex] = m_TAAUExact[m_TAAUExactIndex]->Render(this, m_PrevViewProj, m_FinalProjection, outW, outH);
            }
            const ExactDepth* exactPrev = m_TAAUExact[m_TAAUExactIndex].get();
            const bool exactPrevOk = historyValid && m_TAAUExactValid[exactNow] && exactPrev && m_TAAUExactValid[m_TAAUExactIndex]
                                     && exactPrev->Width() == outW && exactPrev->Height() == outH;
            // 324: the shadow volumes of moving objects (the same boxes as TAA / Temporal Stability): so the edge of a sliding shadow is not
            // held on the static ground (with TAA + NIS the shadow of a lifting target stayed dotted / blotchy). 386: the box test is done
            // once at the internal resolution (MovingShadowMask.cqsh), and TAAU reads the 3x3's mask: done nine times in every output pixel
            // it took 8.6 ms in a maximised view
            static std::vector<glm::vec4> s_TAAUShadowBoxes;
            glm::vec3 towardSun(0.0f, 1.0f, 0.0f);
            if (!Renderer3D::GetMovingShadowBoxes(this, s_TAAUShadowBoxes, towardSun))
                s_TAAUShadowBoxes.clear();
            MergeShadowBoxes(s_TAAUShadowBoxes, 32);
            // The shadows of moving objects while the camera stands: accumulated without them, put on in every frame at the output resolution (SunLit.cqsh). Then
            // also the shadows that slide too slowly to count as moving: a far target's thin one was a dashed, too pale smear in the history
            const bool sunReady = GetSceneShadowMaskTexture() && historyValid && !taauCarry && m_CameraStill && m_TAAUExactValid[exactNow] && taauLightSplit && SunShadowReady();
            static std::vector<glm::vec4> s_SlowBoxes;
            s_SlowBoxes.clear();
            if (sunReady)
                Renderer3D::GetSlowShadowBoxes(this, s_SlowBoxes);
            MergeShadowBoxes(s_SlowBoxes, 16);
            // The motion flag (the scene normals' w), the reactive mask and the sun shadow go into the same internal-resolution mask (r moving
            // shadow volume, g reactive, b motion, a sun shadow): TAAU binds all 16 texture units a fragment stage has on every target GPU
            const uint32_t normals = GetSceneNormalTexture();
            const uint32_t gShadow = GetSceneShadowMaskTexture();
            bool shadowMask = false, internalMask = false;
            if (!s_TAAUShadowBoxes.empty() || !s_SlowBoxes.empty() || normals || taauReactiveUsed)
            {
                auto maskShader = PostProcess::GetShader("MovingShadowMask");
                if (Valid(maskShader))
                {
                    CQ_PROFILE_GPU("Moving Shadow Mask");
                    EnsureTarget(m_TAAUMask, m_Width, m_Height, GL_RGBA8);
                    glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUMask.Framebuffer);
                    glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
                    maskShader->Bind();
                    maskShader->SetInt("u_Depth", 0);
                    maskShader->SetInt("u_Reactive", 1);
                    maskShader->SetInt("u_GNormal", 2);
                    maskShader->SetInt("u_GShadow", 3);
                    maskShader->SetInt("u_HasReactive", taauReactiveUsed ? 1 : 0);
                    maskShader->SetInt("u_HasMotionFlag", normals ? 1 : 0);
                    maskShader->SetInt("u_HasGShadow", gShadow ? 1 : 0);
                    maskShader->SetMat4("u_InvViewProj", m_FinalInvViewProj);
                    maskShader->SetFloat2("u_InTexel", invSize);
                    maskShader->SetInt("u_ShadowBoxCount", (int)(s_TAAUShadowBoxes.size() / 2));
                    maskShader->SetFloat3("u_TowardSun", towardSun);
                    maskShader->SetFloat4Array("u_ShadowBoxes", s_TAAUShadowBoxes.data(), (uint32_t)s_TAAUShadowBoxes.size());
                    maskShader->SetInt("u_SlowBoxCount", (int)(s_SlowBoxes.size() / 2));
                    maskShader->SetInt("u_WholePixel", sunReady ? 1 : 0);
                    {
                        // What the sun sees of every box (u_BoxSeen)
                        const glm::vec3 sun = glm::dot(towardSun, towardSun) > 1e-8f ? glm::normalize(towardSun) : glm::vec3(0.0f, 1.0f, 0.0f);
                        const glm::vec3 right = glm::normalize(glm::cross(std::abs(sun.y) < 0.9f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f), sun)), up = glm::cross(sun, right);
                        std::array<glm::vec4, 64> seen{};
                        const auto fill = [&](const std::vector<glm::vec4>& boxes, size_t first, size_t most) {
                            for (size_t i = 0; i < std::min(boxes.size() / 2, most); ++i)
                            {
                                const glm::vec3 lo(boxes[2 * i]), hi(boxes[2 * i + 1]), center = (lo + hi) * 0.5f, half = glm::abs(hi - lo) * 0.5f;
                                const float spare = 0.02f + 1e-4f * (glm::length(center) + glm::length(half));   // (single precision, far from the origin)
                                seen[2 * i + first] = glm::vec4(glm::dot(center, right), glm::dot(center, up), glm::dot(half, glm::abs(right)) + spare, glm::dot(half, glm::abs(up)) + spare);
                            }
                        };
                        fill(s_TAAUShadowBoxes, 0, 32);
                        fill(s_SlowBoxes, 1, 16);
                        maskShader->SetFloat3("u_SunRight", right);
                        maskShader->SetFloat3("u_SunUp", up);
                        maskShader->SetFloat4Array("u_BoxSeen", seen.data(), (uint32_t)seen.size());
                    }
                    if (!s_SlowBoxes.empty())
                        maskShader->SetFloat4Array("u_SlowBoxes", s_SlowBoxes.data(), (uint32_t)s_SlowBoxes.size());
                    // A metre at one metre distance, in output pixels: how many of the last frames show the shadow at this place (the mask's r, RawFrame.cqsh)
                    maskShader->SetFloat("u_ShadowPixels", 0.5f * (float)outH * std::abs(m_FinalProjection[1][1]));
                    BindTexture(0, GetSceneDepthTexture());
                    BindTexture(1, taauReactiveUsed ? taauReactiveMask : 0);
                    BindTexture(2, normals);
                    BindTexture(3, gShadow);
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                    shadowMask = !s_TAAUShadowBoxes.empty();
                    internalMask = true;
                }
            }
            // 334: the colour of a two-surface pixel's far surface that does not fall into the 3x3 in a separate pass (ExactFill.cqsh; so
            // TAAU's register need does not grow)
            bool exactFar = false;
            bool exactHist = false;
            const float nothing[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
            // Not while the camera stands: every sample then counts by its place (TemporalKernel.h), and the colour of far surfaces does not change, when motion starts the last written one
            // is used (the exact depth of the settled frame is the same as the last motion frame's)
            auto exactFill = PostProcess::GetShader("ExactFill");
            if (!m_CameraStill && m_TAAUExactValid[exactNow] && Valid(exactFill))
            {
                CQ_PROFILE_GPU("Exact Fill");
                EnsureTarget(m_TAAUExactFar, outW, outH, GL_RGBA16F);
                // 352: the far surface's colour history (ExactFill's second output)
                EnsureTarget(m_TAAUFarHist[0], outW, outH, GL_RGBA16F);
                EnsureTarget(m_TAAUFarHist[1], outW, outH, GL_RGBA16F);
                const int farNext = m_TAAUFarHistIndex ^ 1;
                const bool farPrevOk = m_TAAUFarHistValid && exactPrevOk;
                {
                    glNamedFramebufferTexture(m_TAAUExactFar.Framebuffer, GL_COLOR_ATTACHMENT1, m_TAAUFarHist[farNext].Texture, 0);
                    const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
                    glNamedFramebufferDrawBuffers(m_TAAUExactFar.Framebuffer, 2, buffers);
                }
                glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUExactFar.Framebuffer);
                glViewport(0, 0, (GLsizei)outW, (GLsizei)outH);
                // (the shader writes the pixels with two surfaces only: zeros for the whole picture took most of the pass)
                glClearBufferfv(GL_COLOR, 0, nothing);
                glClearBufferfv(GL_COLOR, 1, nothing);
                exactFill->Bind();
                exactFill->SetInt("u_Current", 0);
                exactFill->SetInt("u_Depth", 1);
                exactFill->SetInt("u_History", 2);
                exactFill->SetInt("u_ExactRange", 3);
                exactFill->SetInt("u_ExactPrevRange", 4);
                exactFill->SetInt("u_HasExactPrev", exactPrevOk ? 1 : 0);
                exactFill->SetInt("u_FarHistPrev", 7);
                exactFill->SetInt("u_HasFarHistPrev", farPrevOk ? 1 : 0);
                exactFill->SetMat4("u_InvViewProj", m_FinalInvViewProj);
                exactFill->SetMat4("u_InvViewProjNow", glm::inverse(m_FinalViewProj));
                exactFill->SetMat4("u_PrevViewProj", m_PrevViewProj);
                exactFill->SetFloat2("u_ProjZ", ExactDepth::ProjZ(m_FinalProjection));
                exactFill->SetFloat2("u_InTexel", invSize);
                exactFill->SetFloat2("u_OutTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                exactFill->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
                BindTexture(0, taauInput);
                BindTexture(1, GetSceneDepthTexture());
                BindTexture(2, m_TAAUHistory[m_TAAUIndex].Texture);
                BindTexture(3, m_TAAUExact[exactNow]->RangeTexture());
                BindTexture(4, exactPrevOk ? exactPrev->RangeTexture() : 0);
                BindTexture(7, farPrevOk ? m_TAAUFarHist[m_TAAUFarHistIndex].Texture : 0);
                PostProcess::DrawFullscreenQuad();
                {
                    const GLenum buffers[1] = { GL_COLOR_ATTACHMENT0 };
                    glNamedFramebufferDrawBuffers(m_TAAUExactFar.Framebuffer, 1, buffers);
                }
                glNamedFramebufferTexture(m_TAAUExactFar.Framebuffer, GL_COLOR_ATTACHMENT1, 0, 0);
                m_TAAUFarHistIndex = farNext;
                m_TAAUFarHistValid = true;
                Renderer::GetStats().PostProcessPasses++;
                exactFar = true;
            }
            else
                m_TAAUFarHistValid = m_TAAUFarHistValid && m_CameraStill && m_TAAUExactValid[exactNow] && m_TAAUFarHist[0].Width == outW && m_TAAUFarHist[0].Height == outH;
            // In a moving shadow volume TAAU keeps the 3x3's sun shadow (TAAU.cqsh ShadowOut): only the pixels whose shadow really changes
            // accumulate faster
            const bool shadowWrite = shadowMask && gShadow && historyValid && !taauCarry;
            // TAAU's output slots: 0 the history, 1 the shadow, 2 the separate display, 3 the debug view (TAAU.cqsh); a frame binding a
            // higher slot binds the lower ones too
            const int taauOutputs = taauDebug ? 4 : (separateDisplay ? 3 : (shadowWrite ? 2 : 1));
            if (taauOutputs > 1)
            {
                EnsureTarget(m_TAAUShadowHist[0], outW, outH, GL_R16F);
                EnsureTarget(m_TAAUShadowHist[1], outW, outH, GL_R16F);
            }
            const bool shadowPrevOk = shadowWrite && m_TAAUShadowHistValid && m_TAAUShadowHist[m_TAAUShadowHistIndex].Width == outW
                                      && m_TAAUShadowHist[m_TAAUShadowHistIndex].Height == outH;
            const bool movesOn = !m_CameraStill && historyValid && exactPrevOk;
            const uint32_t motionTiles = m_FinalHasVelocity || (movesOn && internalMask) ? RunMotionTiles(internalMask && !m_CameraStill ? m_TAAUMask.Texture : 0, 0, taauReactiveUsed) : 0;   // (the mask is ExactHist's, which runs while the camera moves)
            // OWN-1: a frame without any of the events (the debug view, a light change, particles / water in the reactive mask, a resized
            // history, the first frame of a stop, a widening field of view) runs a program with them
            // folded out and the camera's stillness folded in (TAAUStill / TAAUMove, Include/TAAUFragment.glsl); the uniforms below are set
            // the same way
            std::shared_ptr<Shader> taauPlain, taauReactive;
            bool rawFits = false;           // the raw samples of the last frames can be used in this one (below)
            bool taauOwnVertices = false;   // the quiet programs make their own triangles (Include/TAARegionVertex.glsl)
            {
                // The fog difference is only written while the camera moves; TAAUMove knows it (with it the full program ran in every moving frame)
                const bool fogDeltaNow = m_CameraStill && m_FogDeltaValid && m_FogDelta.Texture && m_FogDelta.Width == m_Width && m_FogDelta.Height == m_Height;
                // (behind the scene the AR camera picture changes every frame: only the full program knows it)
                const bool calm = !taauDebug && !Renderer3D::GetBackgroundImage() && !lightingFreeze && !taauCarry && !m_TAAUSettleReset && !fogDeltaNow && !(!m_CameraStill && IsFieldOfViewWidening(m_FinalViewProj));
                const bool quiet = calm && !particleFreeze && !taauReactiveUsed;
                // Liste 1 items 2, 4, 14: something transparent in view (water, the windows of a car that drives) concerns the regions around it: they have their own program,
                // the others are drawn as in a quiet frame
                if (calm && taauReactiveUsed && historyValid && internalMask && s_TAAUPlain && (m_CameraStill ? motionTiles || !m_FinalHasVelocity : movesOn && motionTiles))
                {
                    const auto all = [](std::initializer_list<const char*> names) { return std::all_of(names.begin(), names.end(), [](const char* name) { return Valid(PostProcess::GetShader(name)); }); };
                    if (m_CameraStill ? all({ "TAAUStill", "TAAUStillPlain", "TAAUStillRegions", "TAAUStillReactive" })
                                      : all({ "TAAUMove", "TAAUPlain", "TAAUPlainRegions", "TAAUReactive", "ExactHist", "ExactHistMoves" }))
                        taauReactive = PostProcess::GetShader(m_CameraStill ? "TAAUStillReactive" : "TAAUReactive");
                }
                if (quiet || taauReactive)
                {
                    auto quietShader = PostProcess::GetShader(m_CameraStill ? "TAAUStill" : "TAAUMove");
                    if (Valid(quietShader))
                    {
                        taau = quietShader;
                        taauOwnVertices = true;
                    }
                    // Liste 1 item 14: while the camera moves most pixels need only a small part of that program
                    auto plainShader = PostProcess::GetShader("TAAUPlain");
                    // (while the camera stands only for what moves by itself)
                    const bool stillMoves = m_CameraStill && historyValid && m_FinalHasVelocity && motionTiles && m_TAAUExactValid[exactNow];
                    rawFits = Valid(quietShader) && (stillMoves || (movesOn && (motionTiles || !(m_FinalHasVelocity || internalMask))));
                    if (movesOn && rawFits && Valid(plainShader) && s_TAAUPlain)
                        taauPlain = plainShader;
                    // And while it stands still most pixels are out of reach of anything that moves
                    auto stillPlain = PostProcess::GetShader("TAAUStillPlain");
                    if (m_CameraStill && s_TAAUPlain && historyValid && Valid(quietShader) && Valid(stillPlain) && (motionTiles || !m_FinalHasVelocity))
                        taauPlain = stillPlain;
                }
            }
            TrackPictureGrowth();
            // Liste 1 items 2, 4, 7, 11: this frame's input is kept for the next ones while the camera moves: the history is resampled in every frame and loses its fine lines. Not a frame
            // with a flash (calm, above): its picture is another one; what something transparent covers is marked
            const glm::vec3 vignette(VignetteRange(settings), settings.Enabled && settings.Vignette ? 1.0f : 0.0f);
            auto rawShader = PostProcess::GetShader("RawFrame");
            m_RawUsed = m_RawObjects = m_RawKept = false;
            // The first moving frame after a rest has the picture the rest has gathered, better than two raw frames (the second one 2.42 levels from SSAA with them, 2.36 without). After a
            // change of the light the history is not
            const auto rawReady = [&](int count) { return count > (m_TAAULightAge < kRawFrames ? 1 : 2); };
            int rawCount = 0;
            glm::vec4 rawRows[kRawFrames * 3], rawPlace[kRawFrames], rawZoom[kRawFrames];
            {
                if (!historyValid)   // another picture: the earlier ones do not match
                    for (RawFrame& frame : m_RawFrames)
                        frame = RawFrame{};
                static GLint s_MaxSize = 0;
                if (!s_MaxSize)
                    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &s_MaxSize);
                rawFits = rawFits && s_TAAURawFrames && Valid(rawShader) && (GLint)std::max(m_Width * 2, m_Height * 4) <= s_MaxSize;
                if (rawFits)
                {
                    const uint32_t before = m_RawTarget.Texture;
                    EnsureTarget(m_RawTarget, m_Width * 2, m_Height * 4, GL_RGBA16F);
                    if (m_RawTarget.Texture != before)
                        for (RawFrame& frame : m_RawFrames)
                            frame = RawFrame{};
                }
                else if (!s_TAAURawFrames)
                {
                    DestroyTarget(m_RawTarget);
                    DestroyTarget(m_RawVelocity);
                }
                if (rawFits)
                {
                    const auto placeOf = [&](int i) { return glm::vec2((float)((i & 1) * m_Width), (float)((i >> 1) * m_Height)); };
                    CQ_PROFILE_GPU("Raw Frame");
                    const glm::vec2 first = placeOf(m_RawNext);
                    const bool objects = (m_FinalHasVelocity || shadowMask) && motionTiles;   // (m_RawVelocity also says how long a moving shadow's samples hold)
                    const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
                    if (objects)
                    {
                        const uint32_t before = m_RawVelocity.Texture;
                        EnsureTarget(m_RawVelocity, m_Width * 2, m_Height * 4, GL_RG16F);
                        if (m_RawVelocity.Texture != before)
                            for (RawFrame& frame : m_RawFrames)
                                frame.Velocity = false;
                        glNamedFramebufferTexture(m_RawTarget.Framebuffer, GL_COLOR_ATTACHMENT1, m_RawVelocity.Texture, 0);
                        glNamedFramebufferDrawBuffers(m_RawTarget.Framebuffer, 2, buffers);
                    }
                    glBindFramebuffer(GL_FRAMEBUFFER, m_RawTarget.Framebuffer);
                    glViewport((GLint)first.x, (GLint)first.y, (GLsizei)m_Width, (GLsizei)m_Height);
                    rawShader->Bind();
                    rawShader->SetInt("u_Color", 0);
                    rawShader->SetInt("u_Depth", 1);
                    rawShader->SetFloat2("u_First", first);
                    rawShader->SetFloat2("u_ProjZ", ExactDepth::ProjZ(m_FinalProjection));
                    rawShader->SetFloat2("u_OutTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                    rawShader->SetFloat3("u_Vignette", vignette);
                    rawShader->SetFloat3("u_VignetteColor", settings.VignetteColor);
                    rawShader->SetInt("u_MotionTiles", 2);
                    rawShader->SetInt("u_HasMotionTiles", motionTiles ? 1 : 0);
                    rawShader->SetInt("u_Velocity", 3);
                    rawShader->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
                    rawShader->SetInt("u_Mask", 4);
                    rawShader->SetInt("u_HasMask", internalMask ? 1 : 0);
                    rawShader->SetInt("u_HasReactive", taauReactive ? 1 : 0);
                    BindTexture(0, taauInput);
                    BindTexture(1, GetSceneDepthTexture());
                    BindTexture(2, motionTiles);
                    BindTexture(3, m_FinalHasVelocity ? m_Velocity.Texture : 0);
                    BindTexture(4, internalMask ? m_TAAUMask.Texture : 0);
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                    if (objects)
                    {
                        glNamedFramebufferDrawBuffers(m_RawTarget.Framebuffer, 1, buffers);
                        glNamedFramebufferTexture(m_RawTarget.Framebuffer, GL_COLOR_ATTACHMENT1, 0, 0);
                    }
                    m_RawFrames[m_RawNext] = { m_FinalViewProj, m_JitterNDC * 0.5f, m_FrameIndex + 1, objects };
                    m_RawNext = (m_RawNext + 1) % kRawFrames;
                    m_RawKept = !m_CameraStill;
                    // (gl_FragCoord.xy, 1 / distance, 1) -> the clip space of an earlier frame / distance: the shader needs no world position (RawFrames.glsl)
                    const glm::dvec2 projZ(ExactDepth::ProjZ(m_FinalProjection)), out((double)outW, (double)outH), in((double)m_Width, (double)m_Height);
                    glm::dmat4 toClip(1.0);
                    toClip[0][0] = 2.0 / out.x;
                    toClip[1][1] = 2.0 / out.y;
                    toClip[2] = glm::dvec4(0.0, 0.0, projZ.y, 0.0);
                    toClip[3] = glm::dvec4(-1.0, -1.0, -projZ.x, 1.0);
                    const glm::dmat4 toWorld = glm::inverse(glm::dmat4(m_FinalViewProj)) * toClip;
                    for (int age = 0; age < kRawFrames; ++age)
                    {
                        const int i = (m_RawNext - 1 - age + 2 * kRawFrames) % kRawFrames;
                        const RawFrame& frame = m_RawFrames[i];
                        if (!frame.Frame || m_FrameIndex + 1 - frame.Frame >= (uint32_t)kRawFrames)
                            break;
                        const glm::dmat4 rows = glm::transpose(glm::dmat4(frame.ViewProj) * toWorld);
                        const glm::dvec2 middle = 0.5 * in + glm::dvec2(frame.Jitter) * in - 0.5;
                        rawRows[rawCount * 3] = glm::vec4(0.5 * in.x * rows[0] + middle.x * rows[3]);
                        rawRows[rawCount * 3 + 1] = glm::vec4(0.5 * in.y * rows[1] + middle.y * rows[3]);
                        rawRows[rawCount * 3 + 2] = glm::vec4(rows[3]);
                        rawPlace[rawCount] = glm::vec4(frame.Jitter * glm::vec2(in), placeOf(i));
                        const glm::vec2 size = glm::vec2(out / in) * FocalScale(frame.ViewProj, m_FinalViewProj);
                        rawZoom[rawCount] = glm::vec4(size.x, (float)(m_FrameIndex + 1 - frame.Frame), frame.Velocity ? 1.0f : 0.0f, size.y);
                        ++rawCount;
                    }
                    // Another light: this frame's pixels stay within the colours it shows itself (u_RawLight), the next ones no longer take the frames of the old light. Without the
                    // earlier frames this one fell back to the history, which had the old light too (the sun comes back: 11.9 levels from SSAA in that frame, taau_walk_light_change)
                    if (m_TAAULightAge == 0)
                        for (int i = 0; i < kRawFrames; ++i)
                            if (m_RawFrames[i].Frame != m_FrameIndex + 1)
                                m_RawFrames[i] = RawFrame{};
                }
            }
            // The pixels near an object that moves by itself, from the raw samples of the last frames
            const auto drawMoves = [&](const std::shared_ptr<Shader>& movesShader, uint32_t fogDelta)
            {
                CQ_PROFILE_GPU("Exact History Objects");
                movesShader->Bind();
                movesShader->SetInt("u_Depth", 1);
                movesShader->SetInt("u_ExactRange", 2);
                movesShader->SetInt("u_ExactWide", 4);
                movesShader->SetInt("u_MotionTiles", 5);
                movesShader->SetInt("u_RawFrames", 6);
                movesShader->SetInt("u_ExactShare", 7);
                movesShader->SetInt("u_FogDelta", 8);
                movesShader->SetInt("u_RawVelocity", 3);
                movesShader->SetInt("u_HasFogDelta", fogDelta ? 1 : 0);
                movesShader->SetInt("u_RawCount", rawCount);
                movesShader->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
                movesShader->SetInt("u_RawLight", m_TAAULightAge == 0 ? 1 : 0);
                movesShader->SetMat4("u_InvViewProjNow", glm::inverse(m_FinalViewProj));
                movesShader->SetFloat2("u_ProjZ", ExactDepth::ProjZ(m_FinalProjection));
                movesShader->SetFloat2("u_InTexel", invSize);
                movesShader->SetFloat2("u_OutTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                movesShader->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
                movesShader->SetFloat3("u_Vignette", vignette);
                movesShader->SetFloat3("u_VignetteColor", settings.VignetteColor);
                movesShader->SetFloat4Array("u_RawRows", rawRows, (uint32_t)rawCount * 3);
                movesShader->SetFloat4Array("u_RawPlace", rawPlace, (uint32_t)rawCount);
                movesShader->SetFloat4Array("u_RawZoom", rawZoom, (uint32_t)rawCount);
                BindTexture(1, GetSceneDepthTexture());
                BindTexture(2, m_TAAUExact[exactNow]->RangeTexture());
                BindTexture(3, m_RawVelocity.Texture);
                BindTexture(4, m_TAAUExact[exactNow]->WideTexture());
                BindTexture(5, motionTiles);
                BindTexture(6, m_RawTarget.Texture);
                BindTexture(7, m_TAAUExact[exactNow]->ShareTexture());
                BindTexture(8, fogDelta);
                movesShader->SetInt("u_RegionTiles", 9);
                movesShader->SetFloat2("u_RegionTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                movesShader->SetFloat2("u_RegionJitter", m_JitterNDC * 0.5f);
                movesShader->SetFloat2("u_RegionInSize", glm::vec2((float)m_Width, (float)m_Height));
                BindTexture(9, motionTiles);
                PostProcess::DrawWithoutBuffers(PostProcess::RegionVertices((outW + 15) / 16, (outH + 15) / 16));
                BindTexture(9, 0);
                Renderer::GetStats().PostProcessPasses++;
            };
            // 352: the Lanczos-3 sample of TAAU's history while moving in a separate pass (ExactHist.cqsh; so TAAU's register need does
            // not grow)
            auto exactHistShader = PostProcess::GetShader("ExactHist");
            if (!m_CameraStill && exactPrevOk && Valid(exactHistShader))
            {
                CQ_PROFILE_GPU("Exact History");
                const bool rawFog = rawCount > 1 && m_FogDeltaValid && m_FogDelta.Texture && m_FogDelta.Width == m_Width && m_FogDelta.Height == m_Height;
                EnsureTarget(m_TAAUExactHist, outW, outH, GL_RGBA16F);
                glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUExactHist.Framebuffer);
                glViewport(0, 0, (GLsizei)outW, (GLsizei)outH);
                exactHistShader->Bind();
                exactHistShader->SetInt("u_History", 0);
                exactHistShader->SetInt("u_Depth", 1);
                exactHistShader->SetInt("u_ExactRange", 2);
                exactHistShader->SetInt("u_ExactPrevRange", 3);
                exactHistShader->SetMat4("u_InvViewProj", m_FinalInvViewProj);
                exactHistShader->SetMat4("u_InvViewProjNow", glm::inverse(m_FinalViewProj));
                exactHistShader->SetMat4("u_PrevViewProj", m_PrevViewProj);
                exactHistShader->SetFloat2("u_ProjZ", ExactDepth::ProjZ(m_FinalProjection));
                exactHistShader->SetFloat2("u_InTexel", invSize);
                exactHistShader->SetFloat2("u_OutTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                exactHistShader->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
                exactHistShader->SetFloat3("u_Vignette", vignette);
                exactHistShader->SetFloat3("u_VignetteColor", settings.VignetteColor);
                BindTexture(0, m_TAAUHistory[m_TAAUIndex].Texture);
                BindTexture(1, GetSceneDepthTexture());
                BindTexture(2, m_TAAUExact[exactNow]->RangeTexture());
                BindTexture(3, exactPrev->RangeTexture());
                exactHistShader->SetInt("u_Plain", taauPlain ? 1 : 0);
                exactHistShader->SetInt("u_ExactWide", 4);
                exactHistShader->SetInt("u_MotionTiles", 5);
                exactHistShader->SetInt("u_HasMotionTiles", motionTiles ? 1 : 0);
                BindTexture(4, taauPlain || rawCount > 1 ? m_TAAUExact[exactNow]->WideTexture() : 0);
                BindTexture(5, taauPlain || rawCount > 1 ? motionTiles : 0);
                exactHistShader->SetInt("u_RawFrames", 6);
                exactHistShader->SetInt("u_RawCount", rawReady(rawCount) ? rawCount : 0);
                exactHistShader->SetInt("u_RawLight", m_TAAULightAge == 0 ? 1 : 0);
                exactHistShader->SetInt("u_ExactShare", 7);
                BindTexture(7, rawCount > 1 ? m_TAAUExact[exactNow]->ShareTexture() : 0);
                exactHistShader->SetInt("u_FogDelta", 8);
                exactHistShader->SetInt("u_HasFogDelta", rawFog ? 1 : 0);
                BindTexture(8, rawFog ? m_FogDelta.Texture : 0);
                if (rawCount > 0)
                {
                    exactHistShader->SetFloat4Array("u_RawRows", rawRows, (uint32_t)rawCount * 3);
                    exactHistShader->SetFloat4Array("u_RawPlace", rawPlace, (uint32_t)rawCount);
                    exactHistShader->SetFloat4Array("u_RawZoom", rawZoom, (uint32_t)rawCount);
                }
                BindTexture(6, rawCount > 0 ? m_RawTarget.Texture : 0);
                m_RawUsed = rawCount > 1;
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses++;
                exactHist = true;
                // (over the ones above)
                auto movesShader = PostProcess::GetShader("ExactHistMoves");
                if (rawReady(rawCount) && (m_FinalHasVelocity || shadowMask || taauReactive) && motionTiles && Valid(movesShader))
                    drawMoves(movesShader, rawFog ? m_FogDelta.Texture : 0);
            }
            // While the camera stands the rest gathers its samples in place (TemporalKernel.h)
            bool stillMovesDrawn = false;
            if (auto movesShader = PostProcess::GetShader("ExactHistMoves"); m_CameraStill && rawFits && rawReady(rawCount) && Valid(movesShader))
            {
                EnsureTarget(m_TAAUExactHist, outW, outH, GL_RGBA16F);
                glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUExactHist.Framebuffer);
                glViewport(0, 0, (GLsizei)outW, (GLsizei)outH);
                glClearBufferfv(GL_COLOR, 0, nothing);
                drawMoves(movesShader, 0);
                m_RawObjects = true;   // (not m_RawUsed: the textures of the whole picture would take another level each time something starts to move)
                stillMovesDrawn = true;
            }
            // The 16x16 pixel regions in which not every pixel is a plain one
            auto regionShader = PostProcess::GetShader(m_CameraStill ? "TAAUStillRegions" : "TAAUPlainRegions");
            if (!(m_CameraStill || exactHist) || !Valid(regionShader))
                taauPlain = nullptr;
            const bool maskMarks = internalMask && (shadowMask || normals || taauReactive);
            if (taauPlain && m_CameraStill && !motionTiles && !maskMarks)
            {
                // Nothing moves in this frame: the small program for the whole image
                taau = taauPlain;
                taauPlain = nullptr;
            }
            if (taauPlain)
            {
                CQ_PROFILE_GPU("TAAU Plain Regions");
                EnsureTarget(m_TAAUPlainRegions, (outW + 15) / 16, (outH + 15) / 16, GL_R8);
                glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUPlainRegions.Framebuffer);
                glViewport(0, 0, (GLsizei)m_TAAUPlainRegions.Width, (GLsizei)m_TAAUPlainRegions.Height);
                regionShader->Bind();
                regionShader->SetFloat2("u_OutTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                if (m_CameraStill)
                {
                    regionShader->SetInt("u_Mask", 0);
                    regionShader->SetInt("u_HasMask", maskMarks ? 1 : 0);
                    regionShader->SetInt("u_HasReactive", taauReactive ? 1 : 0);
                    regionShader->SetInt("u_MotionTiles", 1);
                    regionShader->SetInt("u_HasMotionTiles", motionTiles ? 1 : 0);
                    regionShader->SetFloat2("u_InSize", glm::vec2((float)m_Width, (float)m_Height));
                    regionShader->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
                    BindTexture(0, maskMarks ? m_TAAUMask.Texture : 0);
                    BindTexture(1, motionTiles);
                }
                else
                {
                    regionShader->SetInt("u_ExactHist", 0);
                    regionShader->SetInt("u_LoopOne", 1);
                    regionShader->SetInt("u_Mask", 1);
                    regionShader->SetInt("u_HasReactive", taauReactive ? 1 : 0);
                    regionShader->SetFloat2("u_InSize", glm::vec2((float)m_Width, (float)m_Height));
                    regionShader->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
                    BindTexture(0, m_TAAUExactHist.Texture);
                    BindTexture(1, taauReactive ? m_TAAUMask.Texture : 0);
                }
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses++;
            }
            // The regions marked above are those in reach of a moving shadow and the ones around moving objects, where the two passes write what the targets were cleared to (with something
            // transparent in reach the mark is another one)
            const bool ownRegions = !taauPlain || !m_CameraStill || !maskMarks || taauReactive;
            const bool sunNow = sunReady && internalMask && !(s_TAAUShadowBoxes.empty() && s_SlowBoxes.empty())
                                && RunSunShadow(settings, taauInput, m_TAAUExact[exactNow]->DepthTexture(), outW, outH, ownRegions ? 0u : m_TAAUPlainRegions.Texture);
            if (!sunNow)
                m_TAAUSunValid = false;
            CQ_PROFILE_GPU("TAAU");
            glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUHistory[ni].Framebuffer);
            glViewport(0, 0, (GLsizei)outW, (GLsizei)outH);
            NoteTemporalStart(historyValid);
            // While the camera stands the weights of this phase's samples are in u_ExactHist's place (that one belongs to a moving camera)
            // (also asked for while it moves: worked out in the first frame of a view, not in the one in which the camera stops)
            const KernelTexture stillKernel = TemporalKernelTexture(JitterPhaseCount(), (float)outW / (float)m_Width);
            const auto prepareResolve = [&](const std::shared_ptr<Shader>& taau)
            {
                taau->Bind();
                taau->SetInt("u_Current", 0);
                taau->SetInt("u_History", 1);
                // Three and a half cycles of the jitter (a frame counts 0.4 on average): with two and a half the picture swung with the jitter's phases by 0.056 levels a frame, 0.040 with it.
                // Not while the light changes. (Below 64: the mark of a moving object is above it in the history's alpha)
                const float cap = (float)JitterPhaseCount() - 0.5f;
                taau->SetFloat("u_AccCap", m_TAAULightAge < kRawFrames ? cap : std::min(1.5f * cap, 63.5f));
                taau->SetFloat("u_AccCapSky", std::min(cap, 42.0f));
                taau->SetInt("u_Depth", 2);
                taau->SetInt("u_Velocity", 4);
                taau->SetInt("u_MotionTiles", 5);
                taau->SetInt("u_HasMotionTiles", motionTiles ? 1 : 0);
                BindTexture(5, motionTiles);
                taau->SetInt("u_ShadowHistory", 3);
                taau->SetInt("u_HasShadowHistory", shadowPrevOk ? 1 : 0);
                taau->SetInt("u_HasShadowFactor", shadowWrite ? 1 : 0);
                taau->SetInt("u_HasMotionFlag", internalMask && normals ? 1 : 0);
                taau->SetInt("u_HasVelocity", m_FinalHasVelocity ? 1 : 0);
                taau->SetInt("u_HistoryValid", historyValid ? 1 : 0);
                taau->SetInt("u_HistoryCarry", taauCarry ? 1 : 0);
                taau->SetInt("u_CameraStill", m_CameraStill ? 1 : 0);
                taau->SetInt("u_LiveBackground", Renderer3D::GetBackgroundImage() ? 1 : 0);
                taau->SetInt("u_SettleReset", m_TAAUSettleReset ? 1 : 0);
                taau->SetInt("u_MinifyHold", (!m_CameraStill && IsFieldOfViewWidening(m_FinalViewProj)) ? 1 : 0);
                taau->SetMat4("u_InvViewProj", m_FinalInvViewProj);
                {
                    // The eye point of this and the previous frame ((0, 0, k, 0) in clip space): for how much the view direction to a
                    // surface turns per frame
                    const auto eyeOf = [](const glm::vec4& e) { return std::abs(e.w) > 1e-12f ? glm::vec3(e) / e.w : glm::vec3(0.0f); };
                    taau->SetFloat3("u_CameraPos", eyeOf(m_FinalInvViewProj[2]));
                    taau->SetFloat3("u_PrevCameraPos", eyeOf(glm::inverse(m_PrevViewProj)[2]));
                }
                taau->SetMat4("u_PrevViewProj", m_PrevViewProj);
                taau->SetFloat2("u_InTexel", invSize);
                taau->SetFloat2("u_OutTexel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                taau->SetFloat2("u_JitterUV", m_JitterNDC * 0.5f);
                taau->SetFloat("u_Feedback", std::clamp(settings.TAAFeedback, 0.5f, 0.97f));
                taau->SetInt("u_HasReactive", internalMask && taauReactiveUsed ? 1 : 0);
                taau->SetInt("u_HasExact", m_TAAUExactValid[exactNow] ? 1 : 0);
                taau->SetInt("u_HasExactHist", exactHist ? 1 : 0);
                taau->SetInt("u_ExactHist", 7);
                taau->SetInt("u_HasExactPrev", exactPrevOk ? 1 : 0);
                taau->SetInt("u_ExactRange", 11);
                taau->SetInt("u_ExactPrevRange", 12);
                BindTexture(11, m_TAAUExactValid[exactNow] ? m_TAAUExact[exactNow]->RangeTexture() : 0);
                BindTexture(12, exactPrevOk ? exactPrev->RangeTexture() : 0);
                taau->SetInt("u_ExactWide", 13);
                // (only the whole program knows the shadow passes' picture: the small one, out of reach of anything that moves, reads the exact depth's range from here also while a shadow moves)
                BindTexture(13, sunNow && taau != taauPlain ? m_TAAUSunLit.Texture : m_TAAUExactValid[exactNow] ? m_TAAUExact[exactNow]->WideTexture() : 0);
                taau->SetInt("u_ExactShare", 14);
                BindTexture(14, m_TAAUExactValid[exactNow] ? m_TAAUExact[exactNow]->ShareTexture() : 0);
                // 336: the previous frame's near surface share (the surface share at the history's place of
                // a sky pixel)
                taau->SetInt("u_ExactPrevShare", 8);
                BindTexture(8, exactPrevOk ? exactPrev->ShareTexture() : 0);
                taau->SetInt("u_ExactFar", 15);
                // While the camera stands: what ExactHistMoves.cqsh made of the raw samples
                taau->SetInt("u_StillMoves", stillMovesDrawn ? 1 : 0);
                BindTexture(15, exactFar ? m_TAAUExactFar.Texture : stillMovesDrawn ? m_TAAUExactHist.Texture : 0);
                // The vertex stage's own texture (Include/TAARegionVertex.glsl): the fragment stage has all of its 16 in use
                BindTexture(16, taauPlain ? m_TAAUPlainRegions.Texture : 0);
                taau->SetInt("u_RegionMask", 16);
                taau->SetInt("u_Regions", taauPlain ? 1 : 0);
                taau->SetFloat2("u_Texel", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                taau->SetInt("u_StillCells", m_CameraStill ? stillKernel.Cells : 0);
                taau->SetInt("u_StillPhase", (int)(m_FrameIndex % JitterPhaseCount()));
                BindTexture(7, exactHist ? m_TAAUExactHist.Texture : m_CameraStill ? stillKernel.Texture : 0);
                // (three textures that only a moving camera needs hold the shadow passes' pictures while it stands: Include/TAAUFragment.glsl)
                taau->SetInt("u_HasSunNow", sunNow ? 1 : 0);
                taau->SetMat4("u_InvViewProjNow", glm::inverse(m_FinalViewProj));
                taau->SetFloat2("u_ProjZ", ExactDepth::ProjZ(m_FinalProjection));
                // The previous frame's depth (internal resolution): the disocclusion test
                const bool prevDepth = PrevDepthUsable() && !sunNow;
                taau->SetInt("u_PrevDepth", 6);
                taau->SetInt("u_HasPrevDepth", prevDepth ? 1 : 0);
                taau->SetMat4("u_PrevInvViewProj", glm::inverse(m_PrevViewProj));
                taau->SetMat4("u_ViewProjNow", m_FinalViewProj);
                taau->SetFloat("u_ProjScale", FocalScale(m_PrevViewProj, m_FinalViewProj));   // a field of view change (right-click aim, a scope)
                taau->SetInt("u_ShadowBoxCount", shadowMask ? (int)(s_TAAUShadowBoxes.size() / 2) : 0);
                taau->SetInt("u_InternalMask", 9);
                BindTexture(9, internalMask ? m_TAAUMask.Texture : 0);
                BindTexture(6, sunNow ? m_TAAUSunNow[m_TAAUSunIndex ^ 1].Texture : prevDepth ? m_PrevDepth : 0);
                // 367: display-space fog difference of this frame's internal samples (RunComposite)
                const bool fogDelta = !sunNow && m_FogDeltaValid && m_FogDelta.Texture && m_FogDelta.Width == m_Width && m_FogDelta.Height == m_Height;
                taau->SetInt("u_FogDelta", 10);
                taau->SetInt("u_HasFogDelta", fogDelta ? 1 : 0);
                BindTexture(10, sunNow ? m_TAAUSunNow[m_TAAUSunIndex].Texture : fogDelta ? m_FogDelta.Texture : 0);
                glTextureParameteri(taauInput, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                BindTexture(0, taauInput);
                BindTexture(1, m_TAAUHistory[m_TAAUIndex].Texture);
                BindTexture(2, GetSceneDepthTexture());
                BindTexture(3, shadowPrevOk ? m_TAAUShadowHist[m_TAAUShadowHistIndex].Texture : 0);
                BindTexture(4, m_FinalHasVelocity ? m_Velocity.Texture : 0);
                taau->SetInt("u_Debug", taauDebug ? 1 : 0);
                taau->SetInt("u_LightingFreeze", lightingFreeze ? 1 : 0);
                taau->SetInt("u_KeepLines", m_TAAULightAge >= kClipAfterLightChange ? 1 : 0);
                taau->SetInt("u_ParticleFreeze", particleFreeze ? 1 : 0);
            };
            // Liste 1 item 8: no empty (GL_NONE) draw buffer below a bound one. The slots used to be 1 debug, 2 display, 3 shadow, with the
            // unused ones empty: with radeonsi from Mesa 26.1 (88986dcc9) the outputs after an empty slot were not written, and in the frames of
            // a muzzle flash (the separate display, slot 2 after the empty debug slot) TAA + NIS showed the display target's stale / undefined
            // content (tnis_fire_pistol_rim: 20 % of the region 50 levels brighter, the next frame covered in cyan noise). Now the shadow (a
            // moving shadow volume, often every frame) is slot 1 and the rarer outputs follow; a frame binding a higher slot binds the lower ones
            // too: the shadow slot then writes the target that is not read next frame (m_TAAUShadowHistValid stays false without shadowWrite),
            // the display slot in the debug view is not shown
            if (taauOutputs > 1)
            {
                glNamedFramebufferTexture(m_TAAUHistory[ni].Framebuffer, GL_COLOR_ATTACHMENT1, m_TAAUShadowHist[m_TAAUShadowHistIndex ^ 1].Texture, 0);
                if (taauOutputs > 2)
                    glNamedFramebufferTexture(m_TAAUHistory[ni].Framebuffer, GL_COLOR_ATTACHMENT2, m_TAAUDisplay.Texture, 0);
                if (taauOutputs > 3)
                    glNamedFramebufferTexture(m_TAAUHistory[ni].Framebuffer, GL_COLOR_ATTACHMENT3, m_TAADebug.Texture, 0);
                const GLenum buffers[4] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3 };
                glNamedFramebufferDrawBuffers(m_TAAUHistory[ni].Framebuffer, taauOutputs, buffers);
            }
            {
                // Liste 1 item 9: the resolve alone (the "TAAU" scope covers every pass of this path up to the output)
                CQ_PROFILE_GPU("TAAU Resolve");
                prepareResolve(taau);
                if (!taauOwnVertices)
                    PostProcess::DrawFullscreenQuad();
                else
                    // These programs make their own triangles (Include/TAARegionVertex.glsl): over their regions, or the image
                    PostProcess::DrawWithoutBuffers(taauPlain ? PostProcess::RegionVertices(m_TAAUPlainRegions.Width, m_TAAUPlainRegions.Height) : 3);
                if (taauPlain && taauReactive)
                {
                    CQ_PROFILE_GPU("TAAU Reactive Regions Draw");
                    prepareResolve(taauReactive);
                    taauReactive->SetInt("u_RegionValue", 1);
                    PostProcess::DrawWithoutBuffers(PostProcess::RegionVertices(m_TAAUPlainRegions.Width, m_TAAUPlainRegions.Height));
                    Renderer::GetStats().PostProcessPasses++;
                }
                if (taauPlain)
                {
                    // The whole program first: its few regions take long, the plain ones fill the GPU beside them
                    CQ_PROFILE_GPU("TAAU Plain Regions Draw");
                    prepareResolve(taauPlain);
                    taauPlain->SetInt("u_RegionValue", 0);
                    PostProcess::DrawWithoutBuffers(PostProcess::RegionVertices(m_TAAUPlainRegions.Width, m_TAAUPlainRegions.Height));
                    Renderer::GetStats().PostProcessPasses++;
                    BindTexture(16, 0);
                }
            }
            if (taauOutputs > 1)
            {
                const GLenum buffers[1] = { GL_COLOR_ATTACHMENT0 };
                glNamedFramebufferDrawBuffers(m_TAAUHistory[ni].Framebuffer, 1, buffers);
                for (int slot = 1; slot < taauOutputs; ++slot)
                    glNamedFramebufferTexture(m_TAAUHistory[ni].Framebuffer, (GLenum)(GL_COLOR_ATTACHMENT0 + slot), 0, 0);
            }
            if (shadowWrite)
                m_TAAUShadowHistIndex ^= 1;
            m_TAAUShadowHistValid = shadowWrite;
            glTextureParameteri(taauInput, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            m_TAAUIndex = ni;
            m_TAAUExactIndex = exactNow;
            m_TAAUValid = true;
            m_TAAURanFrame = m_FrameIndex;
            // 310 / 149: TAA + NIS / FSR 1 / CAS: TAAU magnified, and the chosen spatial upscaler does the sharpening (instead of its own 0.5 x
            // sharpness)
            const bool spatialSharpen = m_SpatialSharpener == UpscalerMode::NIS || m_SpatialSharpener == UpscalerMode::FSR1 ||
                                        m_SpatialSharpener == UpscalerMode::CAS;
            // The sharpening magnifies TAAU's small remaining jitter while the camera is still (as in 285 / 288): first the still-camera
            // holder from FSR 2 / SGSR 2 (owner 4), then the sharpener
            uint32_t taauResult = separateDisplay ? m_TAAUDisplay.Texture : m_TAAUHistory[ni].Texture;
            auto transientShow = PostProcess::GetShader("TransientLight");
            if (taauSplit && Valid(transientShow))
            {
                // 338: shown = TAAU's unlit output + this frame's lit / unlit difference (magnified from the internal resolution, mode
                // 2). 397: with the particles split off, their resolved layer (mode 5, it holds the short light change too) magnified (mode 7)
                const uint32_t taauLayer = ResolveLDRParticleLayer(taauLit);
                EnsureTarget(m_TAAUTransientDisplay, outW, outH, GL_RGBA16F);
                glBindFramebuffer(GL_FRAMEBUFFER, m_TAAUTransientDisplay.Framebuffer);
                glViewport(0, 0, (GLsizei)outW, (GLsizei)outH);
                transientShow->Bind();
                transientShow->SetInt("u_Mode", taauLayer ? 7 : 2);
                transientShow->SetInt("u_Scene", 0);
                transientShow->SetInt("u_Lit", 1);
                transientShow->SetInt("u_Unlit", 2);
                transientShow->SetInt("u_Transmittance", 3);
                transientShow->SetInt("u_HasTransmittance", taauParticleSplit ? 1 : 0);
                transientShow->SetInt("u_Layer", 4);
                ClearTextureUnits({ 5 });   // u_Depth (not read by modes 2 / 7)
                BindTexture(0, taauResult);
                BindTexture(1, taauLit);
                BindTexture(2, m_LDRUnlit.Texture);
                BindTexture(3, taauParticleSplit ? m_ParticleTransmittance.Texture : 0);
                BindTexture(4, taauLayer);
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses++;
                taauResult = m_TAAUTransientDisplay.Texture;
            }
            uint32_t unsharpened = 0;
            bool stateInAlpha = false;   // the shown picture's alpha is the accumulated weight (FXAA.cqsh mode 2)
            // 292: a pixel whose history was just rejected (disoccluded, where an object left) is made of only a few jittered
            // low-resolution samples in the first frames: when a cube was lifted off the wall the wall top's edge stayed stair-stepped for
            // a few frames. As in native TAA (the last pass's FXAA only on rejected pixels) and like Unreal TSR's spatial anti-aliasing on
            // rejected history: FXAA only on pixels with a small accumulated weight, fading as the weight grows (FXAA.cqsh u_MaskMode 2,
            // the mask is the history's alpha)
            CQ_PROFILE_GPU("TAAU Output Passes");
            auto rejectFxaa = PostProcess::GetShader("FXAA");
            if (!taauDebug && Valid(rejectFxaa))
            {
                CQ_PROFILE_GPU("TAAU Reject FXAA");
                EnsureTarget(m_TAAURejectAA, outW, outH, GL_RGBA16F);
                glBindFramebuffer(GL_FRAMEBUFFER, m_TAAURejectAA.Framebuffer);
                glViewport(0, 0, (GLsizei)outW, (GLsizei)outH);
                rejectFxaa->Bind();
                rejectFxaa->SetInt("u_ScreenTexture", 0);
                rejectFxaa->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
                rejectFxaa->SetInt("u_MotionMask", 1);
                rejectFxaa->SetInt("u_UseMotionMask", 1);
                rejectFxaa->SetInt("u_RejectOnly", 0);
                rejectFxaa->SetInt("u_CameraStill", 0);
                rejectFxaa->SetInt("u_MaskMode", 2);
                rejectFxaa->SetInt("u_StateInScreen", taauResult == m_TAAUHistory[ni].Texture ? 1 : 0);
                // 336: output pixels that are fully sky (exact depth) do not enter FXAA
                const uint32_t rejectSky = m_TAAUExactValid[exactNow] && m_TAAUExact[exactNow] ? m_TAAUExact[exactNow]->RangeTexture() : 0;
                rejectFxaa->SetInt("u_SkyRange", 2);
                rejectFxaa->SetInt("u_HasSkyRange", rejectSky ? 1 : 0);
                BindTexture(2, rejectSky);
                BindTexture(0, taauResult);
                BindTexture(1, m_TAAUHistory[ni].Texture);
                PostProcess::DrawFullscreenQuad();
                BindTexture(2, 0);
                rejectFxaa->SetInt("u_HasSkyRange", 0);
                rejectFxaa->SetInt("u_MaskMode", 0);
                taauResult = m_TAAURejectAA.Texture;
                stateInAlpha = true;
                Renderer::GetStats().PostProcessPasses++;
            }
            if (taauDebug)
                taauResult = m_TAADebug.Texture;
            else if (spatialSharpen)
            {
                CQ_PROFILE_GPU("TAAU Hold + Spatial Sharpen");
                taauResult = RunStillHold(4, taauResult, outW, outH, m_ReactiveUsed ? m_Reactive.Texture : 0, 0, m_CameraStill, !historyValid);
                unsharpened = taauResult;
                stateInAlpha = stateInAlpha && unsharpened == m_TAAURejectAA.Texture;   // (the holder's own picture does not carry it)
                taauResult = RunSpatialSharpener(taauResult, outW, outH,
                                                 (AntiAliasing::IsSingleFrame(m_AAMode) || m_AAMode == AntiAliasingMode::SMAA_T2X ? kNISSharpnessScaleTAAUSingleFrame
                                                                                                                                  : kNISSharpnessScaleTAAU) * upSharp);
            }
            // 330: the unsharpened TAAU output on geometric edges (Sharpen.cqsh); not needed if the sharpener did not run (the same
            // texture)
            uint32_t edgeMask = 0;
            if (unsharpened && unsharpened != taauResult)
            {
                CQ_PROFILE_GPU("TAAU Edge Mask");
                edgeMask = RunEdgeMask(outW, outH);
            }
            CQ_PROFILE_GPU("TAAU Final Sharpen");
            toOutput();
            sharpen->Bind();
            sharpen->SetInt("u_ScreenTexture", 0);
            sharpen->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
            sharpen->SetFloat("u_Amount", std::min((spatialSharpen ? 0.0f : 0.5f * upSharp) + ((settings.Sharpen && !m_CASSharpen) ? settings.SharpenAmount : 0.0f), 1.0f));
            sharpen->SetFloat("u_UpscalerAmount", spatialSharpen ? 0.0f : 0.5f * upSharp);   // the part of it that is not the user's own Sharpen
            sharpen->SetFloat4("u_RawShare", RawShare(m_SpatialSharpener));
            sharpen->SetFloat("u_SettledShare", SettledShare(m_SpatialSharpener));
            // While moving the history is resampled every frame and softens (as in TAA): if the camera moved the sharpness increases. 341: when
            // stopping, the increase fades with the motion's blurry history's share in the accumulation (8 / (8 + n); shifted so it reaches zero
            // continuously in 90 frames, no jump at the end of the fade). It used to be removed at once on the settling frame: after a fast turn
            // the wall top blurred at once and sharpened in half a second (high frequency 3.54 -> 2.84 -> 3.20)
            {
                const float n = (float)m_TAAUStillFrames;
                constexpr float kEnd = 8.0f / 98.0f;
                const float settleFade = m_CameraStill ? (m_TAAULastMotionPeak >= 1.0f ? std::max(8.0f / (8.0f + n) - kEnd, 0.0f) / (1.0f - kEnd) : 0.0f) : 1.0f;
                // Liste 1 item 13: per pixel by TAAU's accumulated weight (Sharpen.cqsh mode 3; a young pixel is not sharpened more)
                sharpen->SetInt("u_HasMotionState", settleFade > 0.0f ? 3 : 0);
                sharpen->SetInt("u_MotionState", 5);
                sharpen->SetInt("u_StateInAlpha", stateInAlpha && (unsharpened == taauResult || edgeMask || !unsharpened) ? 1 : 0);
                BindTexture(5, m_TAAUHistory[m_TAAUIndex].Texture);
                sharpen->SetFloat("u_MotionAmount", kTAAMotionSharpen);
                // If there is only sharpness from motion (the NIS path: the static amount 0) the kernel shrinks continuously
                // with the fade
                const bool onlyMotion = (spatialSharpen ? 0.0f : 0.5f * upSharp) + ((settings.Sharpen && !m_CASSharpen) ? settings.SharpenAmount : 0.0f) <= 0.0f;
                sharpen->SetFloat("u_WeightScale", onlyMotion ? settleFade : 1.0f);
            }
            sharpen->SetInt("u_HasUnsharpened", edgeMask ? 1 : 0);
            if (edgeMask)
            {
                // Liste 1 item 7: walking / sliding (not a fast turn) the resampled history gets more of the sharpener's change (Sharpen.cqsh)
                const float turnPx = m_CameraStill ? 0.0f : GetCurrentCameraMotion(m_FinalViewProj).w;
                sharpen->SetFloat("u_SlowMove", m_CameraStill ? 0.0f : 1.0f - std::clamp((turnPx - 2.0f) / 4.0f, 0.0f, 1.0f));
                sharpen->SetFloat3("u_SharpenerShare", SharpenerShare(m_SpatialSharpener));
                sharpen->SetInt("u_Unsharpened", 2);
                sharpen->SetInt("u_EdgeMask", 3);
                // 286: the unsharpened TAAU output on edges is sharpened as much as in native TAA (TAA Sharpness + Sharpen)
                sharpen->SetFloat("u_EdgeAmount", std::min(settings.TAASharpness + ((settings.Sharpen && !m_CASSharpen) ? settings.SharpenAmount : 0.0f), 1.0f));
                BindTexture(2, unsharpened);
                BindTexture(3, edgeMask);
            }
            // 366: an output pixel that is only sky is not sharpened, the TAAU output before NIS is shown (Sharpen.cqsh; there is no texture
            // detail to recover in the clouds): TAAU's slight column-by-column wobble at a 1.5 scale grew with the motion sharpness and NIS and
            // became a vertical comb pattern in the sky the pyramid uncovered while running sideways
            const uint32_t skyRange = (m_TAAUExactValid[m_TAAUExactIndex] && m_TAAUExact[m_TAAUExactIndex]) ? m_TAAUExact[m_TAAUExactIndex]->RangeTexture() : 0;
            sharpen->SetInt("u_SkyMode", skyRange ? 1 : 0);
            sharpen->SetInt("u_SkyRange", 4);
            sharpen->SetInt("u_SkyWide", 6);
            sharpen->SetFloat2("u_Growth", m_PictureGrowth);
            sharpen->SetInt("u_RawFrames", m_RawObjects ? 2 : m_RawUsed ? 1 : 0);
            BindTexture(4, skyRange);
            BindTexture(6, skyRange ? m_TAAUExact[m_TAAUExactIndex]->WideTexture() : 0);
            BindTexture(0, taauResult);
            PostProcess::DrawFullscreenQuad();
            BindTexture(4, 0);
            BindTexture(6, 0);
            BindTexture(5, 0);
            sharpen->SetInt("u_SkyMode", 0);
            sharpen->SetInt("u_RawFrames", 0);
            sharpen->SetFloat2("u_Growth", glm::vec2(0.0f, 1.0f));
            sharpen->SetInt("u_HasMotionState", 0);
            sharpen->SetInt("u_HasUnsharpened", 0);
            sharpen->SetInt("u_StateInAlpha", 0);
            sharpen->SetFloat("u_UpscalerAmount", 0.0f);
            sharpen->SetFloat("u_WeightScale", 1.0f);
            Renderer::GetStats().PostProcessPasses += 2;
            return;
        }

        if (!resample)
        {
            if (casNative)
            {
                toOutput();
                cas->Bind();
                cas->SetInt("u_Source", 0);
                cas->SetFloat2("u_OutOrigin", outOrigin);
                const float w = (float)m_Width;
                const float strength = up == UpscalerMode::CAS ? upSharp : m_CASStrength;
                const float sharp = -1.0f / glm::mix(8.0f, 5.0f, strength);
                SetUInt4(cas, "u_Const0", glm::uvec4(FloatBits(1.0f), FloatBits(1.0f), FloatBits(0.0f), FloatBits(0.0f)));
                SetUInt4(cas, "u_Const1", glm::uvec4(FloatBits(sharp), glm::packHalf2x16(glm::vec2(sharp, 0.0f)), FloatBits(8.0f * w / w), 0u));
                BindTexture(0, cur);
                PostProcess::DrawFullscreenQuad();
            }
            else if (Valid(sharpenPlain))
            {
                // Sharpening (otherwise a copy)
                toOutput();
                sharpenPlain->Bind();
                sharpenPlain->SetInt("u_ScreenTexture", 0);
                sharpenPlain->SetFloat2("u_InverseScreenSize", invSize);
                sharpenPlain->SetFloat("u_Amount", std::min(sharpenAmount, 1.0f));
                // TAA: while moving the history is resampled with a subpixel shift every frame and softens (textures, the gaps
                // between cubes); the sharpness increases on those pixels, and when stopping (when the history sharpens with the
                // re-accumulation) it returns to its old value
                const bool motionSharpen = taa && !ownSharpen;
                sharpenPlain->SetInt("u_MotionState", 1);
                sharpenPlain->SetInt("u_HasMotionState", motionSharpen ? 1 : 0);
                sharpenPlain->SetFloat("u_MotionAmount", motionSharpen ? kTAAMotionSharpen : 0.0f);
                // 366: a pixel that is only sky is not sharpened (the scene depth at the same resolution as the
                // output)
                const uint32_t skyDepth = (motionSharpen && !resample) ? GetSceneDepthTexture() : 0;
                sharpenPlain->SetInt("u_SkyMode", skyDepth ? 2 : 0);
                if (skyDepth)
                {
                    TrackPictureGrowth();
                    sharpenPlain->SetFloat2("u_Growth", m_PictureGrowth);
                    sharpenPlain->SetFloat2("u_ProjZ", ExactDepth::ProjZ(m_FinalProjection));
                }
                sharpenPlain->SetInt("u_SkyRange", 4);
                BindTexture(4, skyDepth);
                BindTexture(0, cur);
                BindTexture(1, motionSharpen ? m_TAAState[m_HistoryIndex].Texture : 0);
                PostProcess::DrawFullscreenQuad();
                BindTexture(4, 0);
                sharpenPlain->SetInt("u_SkyMode", 0);
                sharpenPlain->SetFloat2("u_Growth", glm::vec2(0.0f, 1.0f));
                // The other sharpening passes do not set this uniform: so it does not stay on in the
                // program state
                sharpenPlain->SetInt("u_HasMotionState", 0);
            }
        }
        else
        {
            const float inW = (float)m_Width, inH = (float)m_Height, oW = (float)outW, oH = (float)outH;
            auto down = PostProcess::GetShader("Downsample");
            auto easu = PostProcess::GetShader("FSR_EASU");
            auto rcas = PostProcess::GetShader("FSR_RCAS");
            auto casScale = PostProcess::GetShader("CAS_Scale");
            auto nis = PostProcess::GetShader("NIS");
            // NVIDIA Image Scaling: the compute shader writes the internal resolution image into m_Upscale (the output
            // size)
            auto NISUpscale = [&](uint32_t source, uint32_t w, uint32_t h, float sharpness) -> bool
            {
                NISConfig config{};
                if (!Valid(sharpen) || !NVScalerUpdateConfig(config, sharpness, 0, 0, m_Width, m_Height, m_Width, m_Height, 0, 0, w, h, w, h, NISHDRMode::None))
                    return false;
                EnsureNISResources();
                EnsureTarget(m_Upscale, w, h, GL_RGBA8);
                glNamedBufferSubData(m_NISConstants, 0, sizeof(NISConfig), &config);
                nis->Bind();
                nis->SetInt("in_texture", 0);
                nis->SetInt("coef_scaler", 1);
                nis->SetInt("coef_usm", 2);
                nis->SetInt("out_texture", 0);   // image unit (the engine removes layout(binding), assigned by name)
                glBindBufferBase(GL_UNIFORM_BUFFER, UniformBinding::PostProcessConstants, m_NISConstants);
                BindTexture(0, source);
                BindTexture(1, m_NISCoefScaler);
                BindTexture(2, m_NISCoefUSM);
                glBindImageTexture(0, m_Upscale.Texture, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
                glDispatchCompute((w + 31) / 32, (h + 23) / 24, 1);
                glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);
                glBindImageTexture(0, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA8);
                Renderer::GetStats().PostProcessPasses++;
                return true;
            };
            // 288: with TAA + NIS, while the camera was still, TAA's remaining jitter (a few levels) grew with NIS's sharpening (pixels
            // changing by more than 8 levels 3-4 times native TAA); the same holder on the TAA output before NIS (the one in FSR 2 /
            // SGSR 2; FSR AA has it already)
            if (up == UpscalerMode::NIS && Valid(nis) && m_JitterActive && !m_UseFSR2 && !AntiAliasing::IsSupersampling(aa))
                cur = RunStillHold(3, cur, m_Width, m_Height, m_ReactiveUsed ? m_Reactive.Texture : 0, 0, m_CameraStill, false);
            if (AntiAliasing::IsSupersampling(aa) && Valid(down))
            {
                toOutput();
                down->Bind();
                down->SetInt("u_Source", 0);
                down->SetFloat2("u_OutOrigin", outOrigin);
                down->SetFloat2("u_Scale", glm::vec2(inW / oW, inH / oH));
                down->SetInt("u_Mode", aa == AntiAliasingMode::OGSSAA ? 1 : aa == AntiAliasingMode::FSAA ? 2 : 0);
                BindTexture(0, cur);
                PostProcess::DrawFullscreenQuad();
            }
            else if (up == UpscalerMode::FSR1 && Valid(easu) && Valid(rcas))
            {
                // EASU: internal resolution -> an intermediate target at the output size
                EnsureTarget(m_Upscale, outW, outH, GL_RGBA8);
                glBindFramebuffer(GL_FRAMEBUFFER, m_Upscale.Framebuffer);
                glViewport(0, 0, (GLsizei)outW, (GLsizei)outH);
                easu->Bind();
                easu->SetInt("u_Source", 0);
                easu->SetFloat2("u_OutOrigin", glm::vec2(0.0f));
                SetUInt4(easu, "u_Con0", glm::uvec4(FloatBits(inW / oW), FloatBits(inH / oH), FloatBits(0.5f * inW / oW - 0.5f), FloatBits(0.5f * inH / oH - 0.5f)));
                SetUInt4(easu, "u_Con1", glm::uvec4(FloatBits(1.0f / inW), FloatBits(1.0f / inH), FloatBits(1.0f / inW), FloatBits(-1.0f / inH)));
                SetUInt4(easu, "u_Con2", glm::uvec4(FloatBits(-1.0f / inW), FloatBits(2.0f / inH), FloatBits(1.0f / inW), FloatBits(2.0f / inH)));
                SetUInt4(easu, "u_Con3", glm::uvec4(FloatBits(0.0f), FloatBits(4.0f / inH), 0u, 0u));
                BindTexture(0, cur);
                PostProcess::DrawFullscreenQuad();
                // RCAS: sharpness (0 = the sharpest .. 2 stops less)
                toOutput();
                rcas->Bind();
                rcas->SetInt("u_Source", 0);
                rcas->SetFloat2("u_OutOrigin", outOrigin);
                const float stops = (1.0f - upSharp) * 2.0f;
                const float rs = std::exp2(-stops);
                SetUInt4(rcas, "u_Con", glm::uvec4(FloatBits(rs), glm::packHalf2x16(glm::vec2(rs, rs)), 0u, 0u));
                BindTexture(0, m_Upscale.Texture);
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses++;
            }
            else if (up == UpscalerMode::NIS && Valid(nis) && NISUpscale(cur, outW, outH, (m_UseFSR2 ? kNISSharpnessScaleFSR : kNISSharpnessScale) * upSharp))
            {
                // The NIS output is in an intermediate target at the output size: copied into the output. 149: a non-standard FXAA used to be added
                // here (to smooth NIS's steps; it softened the image, and since the edge mask came from the jittered depth it wobbled the edges while
                // the camera was still). Removed as in the other engines: with temporal AA the AA's temporal upscaler now does the magnification (no
                // steps form), and NIS magnifies only with non-temporal AA (FXAA, SMAA, MSAA ...); Unreal's NIS and Unity's FSR 1 do not add FXAA
                // there either
                toOutput();
                sharpenPlain->Bind();
                sharpenPlain->SetInt("u_ScreenTexture", 0);
                sharpenPlain->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / oW, 1.0f / oH));
                sharpenPlain->SetFloat("u_Amount", 0.0f);
                BindTexture(0, m_Upscale.Texture);
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses++;
            }
            else if ((up == UpscalerMode::Bilinear || up == UpscalerMode::NearestNeighbor || up == UpscalerMode::Lanczos || up == UpscalerMode::SGSR) &&
                     Valid(PostProcess::GetShader("SpatialUpscale")))
            {
                auto spatial = PostProcess::GetShader("SpatialUpscale");
                toOutput();
                spatial->Bind();
                spatial->SetInt("u_Source", 0);
                spatial->SetFloat2("u_OutOrigin", outOrigin);
                spatial->SetFloat2("u_OutSize", glm::vec2(oW, oH));
                spatial->SetFloat2("u_InSize", glm::vec2(inW, inH));
                spatial->SetInt("u_Mode", up == UpscalerMode::NearestNeighbor ? 0 : up == UpscalerMode::Lanczos ? 2 : up == UpscalerMode::SGSR ? 3 : 1);
                // SGSR edge sharpness: Upscaling Sharpness 0..1 -> 1..2 (the official default 2)
                spatial->SetFloat("u_EdgeSharpness", 1.0f + std::clamp(upSharp, 0.0f, 1.0f));
                BindTexture(0, cur);
                PostProcess::DrawFullscreenQuad();
            }
            else if (up == UpscalerMode::CAS && Valid(casScale))
            {
                toOutput();
                casScale->Bind();
                casScale->SetInt("u_Source", 0);
                casScale->SetFloat2("u_OutOrigin", outOrigin);
                const float sharp = -1.0f / glm::mix(8.0f, 5.0f, upSharp);
                SetUInt4(casScale, "u_Const0", glm::uvec4(FloatBits(inW / oW), FloatBits(inH / oH), FloatBits(0.5f * inW / oW - 0.5f), FloatBits(0.5f * inH / oH - 0.5f)));
                SetUInt4(casScale, "u_Const1", glm::uvec4(FloatBits(sharp), glm::packHalf2x16(glm::vec2(sharp, 0.0f)), FloatBits(8.0f * inW / oW), 0u));
                BindTexture(0, cur);
                PostProcess::DrawFullscreenQuad();
            }
            else if (Valid(sharpenPlain))
            {
                // General: bilinear scaling (+ sharpening)
                toOutput();
                sharpenPlain->Bind();
                sharpenPlain->SetInt("u_ScreenTexture", 0);
                sharpenPlain->SetFloat2("u_InverseScreenSize", invSize);
                sharpenPlain->SetFloat("u_Amount", std::min(sharpenAmount, 1.0f));
                BindTexture(0, cur);
                PostProcess::DrawFullscreenQuad();
            }
        }
        if (holdAfterSpatial)
        {
            // 285: the holder on the magnified (and sharpened, FXAA-passed) image while the camera is still, then copied into the
            // real output
            outFBO = outputFramebuffer;
            for (int i = 0; i < 4; ++i)
                outVP[i] = outputViewport[i];
            outOrigin = glm::vec2((float)outputViewport[0], (float)outputViewport[1]);
            const uint32_t held = RunStillHold(4, m_SpatialHold.Texture, outW, outH, holdReactive, holdMotion, holdStill, holdReset);
            toOutput();
            sharpenPlain->Bind();
            sharpenPlain->SetInt("u_ScreenTexture", 0);
            sharpenPlain->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / (float)outW, 1.0f / (float)outH));
            sharpenPlain->SetFloat("u_Amount", 0.0f);
            BindTexture(0, held);
            PostProcess::DrawFullscreenQuad();
            Renderer::GetStats().PostProcessPasses++;
        }
        Renderer::GetStats().PostProcessPasses++;
    }

    namespace { GLuint CompileStage(GLenum type, const std::string& src, std::string& error); }

    void PostProcessStack::Render(const PostProcessSettings& settings, const RenderCamera& camera, float time, bool litScene)
    {
        if (!m_SceneFramebuffer)
            return;
        CQ_PROFILE_SAMPLE("Render.PostProcess", Rendering);
        CQ_PROFILE_GPU("Post Processing");
        m_LitScene = litScene;
        m_TemporalRestarted = false;
        m_CameraCutFrame = false;
        if (const uint32_t lost = LostFrames::Count(); lost != m_LostFrames)
        {
            // The history may hold what a stopped frame left behind
            m_LostFrames = lost;
            ResetTemporalHistory();
            m_AOHasFrame = m_AOPrevValid = false;
        }
        if (const uint32_t changes = ContentChanges::Count(); changes != m_ContentChanges)
        {
            // A replaced picture: its old colour stayed in the lines and edges that the temporal methods hold on to
            m_ContentChanges = changes;
            ResetTemporalHistory();
        }
        m_DisplayExposure = settings.Enabled ? std::exp2(settings.Exposure) : 1.0f;
        // As in Composite.cqsh: a pure 2D scene keeps its colours
        m_DisplayTonemapper = !settings.Enabled || (settings.Tonemap == Tonemapper::Neutral && !litScene) ? 0 : (int)settings.Tonemap;
        if (m_Direct)
        {
            RenderDirect(settings, litScene);
            return;
        }
        ResolveAntiAliasing(settings, camera, litScene);

        GLint outputFBO = 0;
        GLint outputViewport[4];
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &outputFBO);
        glGetIntegerv(GL_VIEWPORT, outputViewport);
        GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
        GLboolean blend = glIsEnabled(GL_BLEND);
        GLboolean cull = glIsEnabled(GL_CULL_FACE);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);

        m_AOValid = false;
        m_DepthTilesOf = 0;
        const QualityPreset& quality = QualitySettings::GetPreset();
        if ((settings.Enabled || m_AOView) && settings.AmbientOcclusion && quality.EnableSSAO)
            RunSSAO(settings, camera, time);
        else
            m_AOHasFrame = m_AOPrevValid = false;   // the next drawing with AO has no previous occlusion to compare with

        // The HDR effect chain: scene -> (SSR + clouds + volumetric fog) -> TAA -> depth of field -> motion blur
        const float deltaTime = m_LastTime < 0.0f ? 0.0f : std::clamp(time - m_LastTime, 0.0f, 0.5f);
        // If the view skipped application frames (its tab was hidden, it waited with Realtime off) the world advanced meanwhile: the
        // history is stale. If the whole application stopped (the window went to the back / Alt+Tab, minimised, a hitch) the view was
        // drawn in the previous application frame too and the world advances at most one (clamped) step: the history is valid. The
        // wall clock used to be checked; after switching windows and back the temporal history restarted, and the image flashed for a
        // moment and faded back to its old state in ~2 seconds
        const uint64_t frame = TimeManager::GetFrameCount();
        const bool skippedFrames = m_LastRunFrame != UINT64_MAX && frame > m_LastRunFrame + 1;
        m_LastRunFrame = frame;
        if (m_LastTime >= 0.0f && time - m_LastTime > 0.5f && skippedFrames)
            m_HistoryValid = false;   // the view was not drawn for a while: the old history is not trusted
        m_LastTime = time;
        // A camera cut (a teleport, a respawn): the previous frame's image has nothing to do with this frame, and the temporal methods restart.
        // FSR 2 kept the thin detail locks left from the old position and left the image broken even while still (faint gaps, dark edges)
        // If the view was not drawn for a while (its tab was hidden, it waited with Realtime off, a long hitch) the temporal history is stale:
        // the image left from the old camera mixed with the new frame and faded as a faint copy for a while (when returning to the Viewport
        // while playing)
        {
            const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
            // During recording (Recorder, a fixed time step) the frames are slow in real time (encoding): looked at with the wall clock
            // TAA restarted every frame, and anti-aliasing never accumulated in the recorded video (thin detail flickered with the
            // jitter cycle)
            if (m_LastRunSeconds >= 0.0 && now - m_LastRunSeconds > 0.25 && TimeManager::GetCaptureDeltaTime() <= 0.0f && skippedFrames)
                ResetTemporalHistory();
            m_LastRunSeconds = now;
        }
        if (m_HasPrevViewProj && !camera.Orthographic)
        {
            // A camera cut: a displacement of more than 2 m and more than 4 times the previous frame's step in a frame (a teleport, a view
            // point change; a continuously large step in a fast vehicle / at a low FPS does not count as a cut) or a turn of more than 60
            // degrees. The old threshold was 8 m: between the view points in a room the history mixed into the new image
            const glm::mat4 prevInv = glm::inverse(m_PrevViewProj);
            const glm::mat4 curInv = glm::inverse(camera.Projection * camera.View);
            auto unproject = [](const glm::mat4& inv, float z) {
                const glm::vec4 p = inv * glm::vec4(0.0f, 0.0f, z, 1.0f);
                return glm::vec3(p) / (std::abs(p.w) > 1e-12f ? p.w : 1.0f);
            };
            const glm::vec3 prevNear = unproject(prevInv, -1.0f), curNear = unproject(curInv, -1.0f);
            const glm::vec3 prevDir = glm::normalize(unproject(prevInv, 0.5f) - prevNear), curDir = glm::normalize(unproject(curInv, 0.5f) - curNear);
            const glm::vec4 e = prevInv[2];
            const bool jumped = std::abs(e.w) > 1e-12f && glm::distance(glm::vec3(e) / e.w, camera.Position) > 8.0f;
            const float step = glm::distance(prevNear, curNear);
            const bool teleported = step > 2.0f && step > 4.0f * std::max(m_LastCameraStep, 0.05f);
            m_LastCameraStep = step;
            if (jumped || teleported || glm::dot(prevDir, curDir) < 0.5f)
            {
                m_CameraCutFrame = true;
                m_HistoryValid = false;
                m_FSR2Valid = false;
                m_DLSSValid = false;
                m_XeSSValid = false;
                m_MetalFXValid = false;
                m_TAAUValid = false;
                m_SGSR2Valid = false;
                m_T2xValid = false;
                m_StabValid = false;
            }
        }
        m_DeltaTime = deltaTime;
        m_Source = GetSceneColorTexture();
        m_AOApplied = false;
        const bool fx = settings.Enabled && !m_PointUpscale;
        // 363: anti-aliasing passes also run in an editor debug view (effects off, SetDebugViewAntiAliasing)
        const bool aaFx = (settings.Enabled || m_DebugViewAA) && !m_PointUpscale;
        // Native TAA resolves this frame (the same condition as below): the reflection is added after it (ApplyDeferredSSR)
        m_DeferredSSRTexture = 0;
        m_DeferSSR = aaFx && !m_HoldTemporalHistory && UsesTAAResolve(m_AAMode, settings) && !camera.Orthographic && !IsLDRTemporalUpscaler(m_Upscaler) && !m_UseFSR2 &&
                     !m_UseDLSS && !m_UseXeSS && !m_UseMetalFX;
        if (fx)
            RunSceneEffects(settings, camera, time);
        else if (aaFx && m_AOView && settings.AmbientOcclusion)
            ApplyAOViewBeforeAA();   // 363: the Ambient Occlusion view's AO goes through the anti-aliasing (PostProcessEffects.cpp)
        m_TAAResolved = false;
        // With TAAU selected the temporal anti-aliasing is TAAU itself (as in Unreal the temporal upscaler replaces TAA)
        if (m_HoldTemporalHistory)
            ;   // debug view: TAA does not run, the history stays at the last lit frame
        else if (aaFx && UsesTAAResolve(m_AAMode, settings) && !camera.Orthographic && !IsLDRTemporalUpscaler(m_Upscaler) && !m_UseFSR2 && !m_UseDLSS && !m_UseXeSS && !m_UseMetalFX)
            RunTAA(settings, camera);
        else
            m_HistoryValid = false;
        // SMAA T2x / TAAU: the resolve in RunFinal (LDR); the velocity vectors and this frame's jittered
        // inverse matrix now
        const bool t2xSeparate = m_AAMode == AntiAliasingMode::SMAA_T2X && !UsesTAAResolve(m_AAMode, settings);
        if (aaFx && (t2xSeparate || IsLDRTemporalUpscaler(m_Upscaler) || m_UseFSR2 || m_UseDLSS || m_UseXeSS || m_UseMetalFX) && !camera.Orthographic && m_JitterActive)
        {
            m_FinalHasVelocity = RenderObjectVelocity(camera);
            m_FinalInvViewProj = glm::inverse(JitteredProjection(camera) * camera.View);
            m_FinalViewProj = camera.Projection * camera.View;
            m_FinalProjection = camera.Projection;
            m_FinalCameraPos = glm::vec3(glm::inverse(camera.View)[3]);
            const glm::mat4 now = camera.Projection * camera.View;
            const bool still = IsCameraStill(now);
            m_CameraStill = still;
            // The image corners and the centre on the far plane: the shift on screen (pixels) with this and the
            // previous frame's matrix
            {
                float maxShift = m_HasPrevViewProj ? 0.0f : 1e9f;
                if (m_HasPrevViewProj)
                {
                    const glm::mat4 invNow = glm::inverse(now);
                    const glm::vec2 half(0.5f * (float)m_Width, 0.5f * (float)m_Height);
                    for (const glm::vec2 c : { glm::vec2(-1.0f, -1.0f), glm::vec2(1.0f, -1.0f), glm::vec2(-1.0f, 1.0f), glm::vec2(1.0f, 1.0f), glm::vec2(0.0f) })
                    {
                        glm::vec4 w = invNow * glm::vec4(c, 0.999f, 1.0f);
                        w /= w.w;
                        glm::vec4 q = m_PrevViewProj * w;
                        if (std::abs(q.w) < 1e-6f) { maxShift = 1e9f; break; }
                        q /= q.w;
                        maxShift = std::max(maxShift, glm::length((glm::vec2(q) - c) * half));
                    }
                }
                m_CameraNearlyStill = maxShift < 0.02f;
                // 341: the first frame the camera stops after a fast motion (a turn, a sideways slide): TAAU's history, resampled and
                // blurred throughout the motion, counts as worth fewer samples
                // 327 / 328: a frame where only the field of view widened (releasing the aim) does not count: its history is not blurred, and
                // the reset after it made the gaps between the cubes blink for ~0.3 s
                if (!still && !IsFieldOfViewWidening(now))
                    m_TAAUMotionPeak = std::max(m_TAAUMotionPeak * 0.8f, std::min(maxShift, 1e4f));
                m_TAAUSettleReset = still && !m_TAAUWasStill && m_TAAUMotionPeak >= 4.0f;
                if (still && !m_TAAUWasStill)
                {
                    m_TAAULastMotionPeak = m_TAAUMotionPeak;
                    m_TAAUMotionPeak = 0.0f;
                }
                m_TAAUStillFrames = still ? std::min(m_TAAUStillFrames + 1, 1000) : 0;
                m_TAAUWasStill = still;
            }
            if (m_AAMode != AntiAliasingMode::SMAA_T2X)
                m_T2xValid = false;
            if (m_Upscaler != UpscalerMode::TAAU)
                m_TAAUValid = false;
            if (m_Upscaler != UpscalerMode::SGSR2)
                m_SGSR2Valid = false;
            if (!m_UseFSR2)
                m_FSR2Valid = false;
            if (!m_UseDLSS)
                m_DLSSValid = false;
            if (!m_UseXeSS)
                m_XeSSValid = false;
            if (!m_UseMetalFX)
                m_MetalFXValid = false;
            // FSR 2 camera data (from the OpenGL perspective matrix)
            const glm::mat4& P = camera.Projection;
            m_FinalFovY = 2.0f * std::atan(1.0f / std::max(std::abs(P[1][1]), 1e-6f));
            m_FinalNear = P[3][2] / (P[2][2] - 1.0f);
            m_FinalFar = P[3][2] / (P[2][2] + 1.0f);
        }
        else
        {
            m_T2xValid = false;
            m_TAAUValid = false;
            m_SGSR2Valid = false;
            m_FSR2Valid = false;
            m_DLSSValid = false;
            m_XeSSValid = false;
            m_MetalFXValid = false;
        }
        // Temporal stability in the single-frame methods (in RunFinal, after the anti-aliasing): the object motion vectors,
        // this frame's (unjittered) inverse matrix and whether the camera moved, now
        if (aaFx && m_StabilityActive && !camera.Orthographic)
        {
            // SMAA T2x: the velocity vectors and the jittered inverse matrix were prepared above (for the T2x resolve); the layer uses the
            // unjittered matrix
            const bool t2xPrepared = t2xSeparate && m_JitterActive;
            if (!t2xPrepared)
                m_FinalHasVelocity = RenderObjectVelocity(camera);
            m_StabInvViewProj = glm::inverse(camera.Projection * camera.View);
            const glm::mat4 now = camera.Projection * camera.View;
            const bool still = IsCameraStill(now);
            m_CameraStill = still;
        }
        else
            m_StabValid = false;
        if (fx && settings.DepthOfField)
            RunDepthOfField(settings, camera);
        if (fx && settings.MotionBlur)
            RunMotionBlur(settings, camera);
        // Full Screen Pass (Before Post Processing): on the HDR scene colour
        for (const auto& pass : settings.FullScreenPasses)
            if (!pass.AfterPostProcess)
            {
                RenderTarget& out = NextHDRTarget();
                if (RunFullScreenPass(pass, m_Source, out, time))
                    m_Source = out.Texture;
            }
        m_UseAutoExposure = false;
        if (fx && settings.AutoExposure)
        {
            if (m_HoldTemporalHistory && m_AdaptValid)
                m_UseAutoExposure = true;   // frozen: the last adaptation value (m_Adapt[m_AdaptIndex]) is used as it is
            else
                RunAutoExposure(settings, deltaTime);
        }
        else if (!m_HoldTemporalHistory)
            m_AdaptValid = false;

        if (settings.Enabled && settings.Bloom && quality.EnableBloom)
            RunBloom(settings);
        else
            m_BloomResult = 0;
        // 336: the jitter pattern shifts only while the camera moves (RunComposite). The previous matrix is kept here every frame (in
        // views that keep a history, e.g. Path Tracing, m_PrevViewProj is not updated: the pattern shifted while the camera was still)
        {
            const glm::mat4 vpNow = camera.Projection * camera.View;
            bool same = m_DitherPrevValid;
            for (int c = 0; c < 4 && same; ++c)
                for (int r = 0; r < 4 && same; ++r)
                    same = std::abs(vpNow[c][r] - m_DitherPrevViewProj[c][r]) <= 1e-6f * std::max(1.0f, std::abs(vpNow[c][r]));
            // Only with a jittered temporal method (the TAA family): the pattern stayed fixed on top of their output. The Path Tracing
            // view has its own accumulation (temporal AA off), and with single-frame methods the pattern falls on the same place every
            // frame anyway
            m_DitherAnimate = !camera.Orthographic && !same && m_JitterActive;
            m_DitherPrevViewProj = vpNow;
            m_DitherPrevValid = true;
        }
        // 367: distance fog depends on the camera position. Flying back, the fog over the pyramid's faces grows every frame and TAAU's
        // history (blended over ~8 frames) lagged behind it: the faces were ~2 levels darker while moving and brightened for half a second
        // after stopping. When the camera has moved, the composite also writes the difference between this frame's display colour and the
        // same pixel with the previous camera's fog amount; TAAU adds it to the reprojected history
        m_FogDeltaRun = false;
        if (m_WantFogDelta && m_HasPrevViewProj && !m_HoldTemporalHistory && !camera.Orthographic)
        {
            const auto eyeOf = [](const glm::vec4& e) { return std::abs(e.w) > 1e-12f ? glm::vec3(e) / e.w : glm::vec3(0.0f); };
            m_FogPrevCameraPos = eyeOf(glm::inverse(m_PrevViewProj)[2]);
            m_FogCameraPos = eyeOf(glm::inverse(camera.Projection * camera.View)[2]);
            if (glm::distance(m_FogCameraPos, m_FogPrevCameraPos) > 1e-5f)
            {
                m_FogDeltaRun = true;
                m_FogInvViewProj = glm::inverse(JitteredProjection(camera) * camera.View);
            }
        }
        RunComposite(settings, time);
        // GBAA / SRAA: the edge distance or the multisampled geometry target (for the resolve in
        // RunFinal)
        m_GeometryReady = false;
        if (m_AAMode == AntiAliasingMode::GBAA || m_AAMode == AntiAliasingMode::SRAA)
            RenderAAGeometry(camera);
        const bool afterPasses = std::any_of(settings.FullScreenPasses.begin(), settings.FullScreenPasses.end(),
                                             [](const FullScreenPassEntry& p) { return p.AfterPostProcess; });
        if (!afterPasses)
        {
            ScopedColorZeroOnly colorOnly((GLuint)outputFBO);
            RunFinal(settings, (uint32_t)outputFBO, outputViewport);
        }
        else
        {
            // Full Screen Pass (After Post Processing): the final image into an intermediate target, the
            // passes, then copied into the output
            const uint32_t w = (uint32_t)std::max(outputViewport[2], 1), h = (uint32_t)std::max(outputViewport[3], 1);
            EnsureTarget(m_AfterPass[0], w, h, GL_RGBA8);
            EnsureTarget(m_AfterPass[1], w, h, GL_RGBA8);
            const int local[4] = { 0, 0, (int)w, (int)h };
            RunFinal(settings, m_AfterPass[0].Framebuffer, local);
            int cur = 0;
            for (const auto& pass : settings.FullScreenPasses)
                if (pass.AfterPostProcess && RunFullScreenPass(pass, m_AfterPass[cur].Texture, m_AfterPass[1 - cur], time))
                    cur = 1 - cur;
            // A full-screen copy into the output (the output buffer may have integer attachments: a
            // draw instead of a blit)
            static GLuint copyProgram = 0;
            if (!copyProgram)
            {
                std::string err;
                const char* vs = "#version 450 core\nlayout(location = 0) in vec2 a_Position;\nlayout(location = 1) in vec2 a_TexCoord;\n"
                                 "out vec2 v_UV;\nvoid main() { v_UV = a_TexCoord; gl_Position = vec4(a_Position, 0.0, 1.0); }\n";
                const char* fs = "#version 450 core\nin vec2 v_UV;\nlayout(location = 0) out vec4 o_Color;\nuniform sampler2D u_Source;\n"
                                 "void main() { o_Color = texture(u_Source, v_UV); }\n";
                GLuint v = CompileStage(GL_VERTEX_SHADER, vs, err), f = CompileStage(GL_FRAGMENT_SHADER, fs, err);
                copyProgram = glCreateProgram();
                glAttachShader(copyProgram, v);
                glAttachShader(copyProgram, f);
                glLinkProgram(copyProgram);
                glDeleteShader(v);
                glDeleteShader(f);
            }
            ScopedColorZeroOnly colorOnly((GLuint)outputFBO);
            glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)outputFBO);
            glViewport(outputViewport[0], outputViewport[1], outputViewport[2], outputViewport[3]);
            glUseProgram(copyProgram);
            glBindTextureUnit(0, m_AfterPass[cur].Texture);
            glUniform1i(glGetUniformLocation(copyProgram, "u_Source"), 0);
            PostProcess::DrawFullscreenQuad();
        }

        // This frame's depth for the next frame's TAA / TAAU disocclusion test (after all passes)
        // In the debug view the previous frame's depth and matrix stay at the last lit frame (matching the frozen TAA / GI
        // history)
        if (!m_HoldTemporalHistory)
        {
            SavePrevDepth(aaFx && !camera.Orthographic && m_JitterActive);
            if (aaFx)
                KeepBackgroundImage();
            // For the next frame: the unjittered view-projection (TAA / motion blur reprojection), the requests
            m_PrevViewProj = camera.Projection * camera.View;
            m_HasPrevViewProj = true;
        }
        ++m_FrameIndex;
        // In the debug view (F1/F2/F4 in the game, 275) the next frame's requests (the scene target's attachments, the sample count,
        // the jitter) stay as in the last lit frame: when they changed the scene targets were rebuilt and the whole temporal history
        // was reset (resetting the history when the targets are rebuilt is right; returning to F3 still showed a transparent fade /
        // reconvergence)
        if (!m_HoldTemporalHistory)
        {
            // The anti-aliasing requests (the next frame's scene target and jitter)
            const AntiAliasingMode next = m_AAMode;
            const bool temporal = aaFx && !camera.Orthographic && UsesTAAResolve(next, settings);
            const bool t2x = aaFx && !camera.Orthographic && next == AntiAliasingMode::SMAA_T2X && !temporal;
            const bool taau = aaFx && !camera.Orthographic && IsLDRTemporalUpscaler(m_Upscaler);
            // DLSS uses FSR 2's jitter sequence too (Halton 2,3; phase count 8 x scale², NVIDIA's recommendation)
            const bool fsr2 = aaFx && (m_UseFSR2 || m_UseDLSS || m_UseXeSS || m_UseMetalFX);
            m_WantTAA = temporal || t2x || taau || fsr2;   // jitter (+ the normal attachment for the motion flag)
            m_WantTXAA = temporal && next == AntiAliasingMode::TXAA && !fsr2;
            // Temporal Stability: the jitter is applied to the scene with the multisampled methods too (like TXAA); when it was not
            // applied, TAA undid a jitter that was not there, and moved the image by half a pixel and softened it
            m_WantMultisampleTAA = temporal && !taau && !fsr2 && (next == AntiAliasingMode::MSAA || next == AntiAliasingMode::CSAA || next == AntiAliasingMode::EQAA
                                                                  || next == AntiAliasingMode::RGSS || next == AntiAliasingMode::SGSSAA);
            // TAAU: a 16-position Halton jitter; FSR 2: the SDK's sequence (the temporal upscaler replaces the
            // anti-aliasing)
            m_WantTAAVariant = fsr2 ? 4 : taau ? 0 : next == AntiAliasingMode::TSAA ? 1 : next == AntiAliasingMode::TSSAA ? 2 : t2x ? 3 : 0;
            switch (next)
            {
                case AntiAliasingMode::MSAA:   m_WantSamples = (uint32_t)std::clamp(settings.MSAASamples, 2, 8); break;
                case AntiAliasingMode::RGSS:   m_WantSamples = 4; break;
                case AntiAliasingMode::SGSSAA: m_WantSamples = 8; break;
                case AntiAliasingMode::TXAA:   m_WantSamples = 4; break;
                default:                       m_WantSamples = 1; break;
            }
            m_WantSampleShading = next == AntiAliasingMode::RGSS || next == AntiAliasingMode::SGSSAA;
            if (next == AntiAliasingMode::EQAA)
                m_WantCoverageSamples = settings.EQAASamples >= 16 ? 16u : settings.EQAASamples >= 8 ? 8u : 4u;
            else if (next == AntiAliasingMode::CSAA && AntiAliasing::GetRealCaps().NVCoverage)
                m_WantCoverageSamples = 16;
            else
                m_WantCoverageSamples = 0;
            m_WantRenderScale = (aaFx && !m_PointUpscale) ? AntiAliasing::RenderScale(settings, next, m_Upscaler) : 1.0f;
            m_WantGeometry = next == AntiAliasingMode::GBAA || next == AntiAliasingMode::SRAA;
            // Temporal stability in the single-frame methods: motion data (object motion vectors, the previous position) is gathered
            // SMAA T2x: it combines two jitter positions, and detail thinner than a pixel still blinked while moving; the layer runs
            // on T2x's combined output (the output is fixed while still, the layer does not touch it)
            m_WantStability = aaFx && !camera.Orthographic && settings.TemporalStability && AntiAliasing::HasTemporalStability() && !temporal && !taau && !fsr2
                              && (AntiAliasing::IsSingleFrame(next) || t2x);
            // 367: the composite writes the fog difference for the LDR temporal filters (TAAU, Temporal Stability)
            m_WantFogDelta = (taau && !fsr2) || m_WantStability || (fsr2 && m_UseFSR2 && !m_UseDLSS && !m_UseXeSS && !m_UseMetalFX);
            m_WantDetailLodBias = taau && !fsr2;
            // 397: native TAA (TAA / TSAA / TSSAA, FXAA / SMAA / SSAA with Temporal Stability) accumulates without the particles
            // ... and TAAU / FSR 2 (the LDR temporal methods: the particle-free scene goes through Composite once more, RenderLDRSplit)
            const bool ldrTemporal = (taau && !fsr2) || (fsr2 && m_UseFSR2 && !m_UseDLSS && !m_UseXeSS && !m_UseMetalFX);
            m_WantSeparateTranslucency = ((temporal && !taau && !fsr2) || ldrTemporal) && ConsoleSystem::Overrides().SeparateTranslucency != 0;
            m_WantSeparateTranslucencyLDR = m_WantSeparateTranslucency && ldrTemporal;
        }
        if (!m_HoldTemporalHistory)
        {
            const bool ssgi = settings.ScreenSpaceGI && !settings.RayTracedGI;   // No screen-traced GI while Ray Traced GI is on
            m_WantNormals = fx && (settings.ScreenSpaceReflections || ssgi) && !camera.Orthographic;
            m_WantAlbedo = fx && ssgi && !camera.Orthographic;
            // 290: AO (screen-space or ray-traced) is applied only to the indirect lighting: ask for that attachment (no AO with an
            // orthographic camera)
            m_WantIndirect = fx && settings.AmbientOcclusion && !camera.Orthographic;
            if (!m_WantAlbedo)
                m_GIHistoryValid = false;
        }
        m_WantDirect = false;
        if (WantsDirect(settings))
            SetDirectWishes(settings, litScene);
        // 345: this frame was drawn with the configuration the previous frame asked for (BeginScene); if the next frame's request
        // differs the frame is stale, and the view redraws it at once with the new configuration (TakeTemporalWarmup)
        const SceneConfig wanted = WantedSceneConfig();
        m_ConfigStale = m_BeganConfigValid && !(wanted == m_BeganConfig);
        // The temporal sampling (method / jitter sequence) changed: this frame's samples do not belong to the new method's history, and
        // the method restarts on the frame redrawn with the new configuration (the warm-up goes on with that method's cycle). With the
        // Game tab open before (drawn with TAA), choosing TSAA and pressing Play drew the first frame with TAA's jitter, that sample
        // stayed in the TSAA history and the edges slid slowly for more than 20 frames (pixels changing by more than 8 levels in 20 frames
        // 0.4 %). The debug view turning the jitter off (the history freezes, 275) does not count here
        if (m_ConfigStale && (wanted.TAAVariant != m_BeganConfig.TAAVariant || wanted.TXAA != m_BeganConfig.TXAA ||
                              wanted.MultisampleTAA != m_BeganConfig.MultisampleTAA || wanted.Stability != m_BeganConfig.Stability))
        {
            m_HistoryValid = false;
            m_T2xValid = false;
            m_StabValid = false;
            m_TAAUValid = false;
            m_FSR2Valid = false;
            m_FSR2HoldValid = false;
            m_DLSSValid = false;
            m_XeSSValid = false;
            m_MetalFXValid = false;
            m_SGSR2Valid = false;
        }

        glActiveTexture(GL_TEXTURE0);
        if (depthTest) glEnable(GL_DEPTH_TEST);
        if (blend) glEnable(GL_BLEND);
        if (cull) glEnable(GL_CULL_FACE);
        glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)outputFBO);
        glViewport(outputViewport[0], outputViewport[1], outputViewport[2], outputViewport[3]);
    }

    namespace
    {
        // Image Effect Shader programs (recompiled when the file changes)
        struct FullScreenProgram { GLuint Program = 0; std::filesystem::file_time_type Time{}; std::string Error; bool UsualDepth = false; };
        std::unordered_map<std::string, FullScreenProgram>& FullScreenPrograms()
        {
            static auto* m = new std::unordered_map<std::string, FullScreenProgram>();
            return *m;
        }

        GLuint CompileStage(GLenum type, const std::string& src, std::string& error)
        {
            GLuint s = glCreateShader(type);
            const char* c = src.c_str();
            glShaderSource(s, 1, &c, nullptr);
            glCompileShader(s);
            GLint ok = 0;
            glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
            if (!ok)
            {
                char log[2048];
                glGetShaderInfoLog(s, sizeof(log), nullptr, log);
                error = log;
                glDeleteShader(s);
                return 0;
            }
            return s;
        }

        GLuint FullScreenProgramFor(const std::string& path)
        {
            const std::string file = SceneSerializer::ResolveAssetPath(path);
            std::error_code ec;
            const auto t = std::filesystem::last_write_time(file, ec);
            if (ec)
                return 0;
            auto& p = FullScreenPrograms()[file];
            if (p.Time == t && (p.Program || !p.Error.empty()))
                return p.Program;
            p.Time = t;
            if (p.Program)
                glDeleteProgram(p.Program);
            p.Program = 0;
            p.Error.clear();
            std::ifstream f(file);
            std::stringstream ss;
            ss << f.rdbuf();
            // u_Depth is the usual depth for the effect: every read of it is converted, or the effect gets a texture of its own
            std::string effect = ss.str();
            p.UsualDepth = !SceneDepth::WrapReads(effect, "u_Depth");
            if (p.UsualDepth)
                effect = ss.str();
            const char* vs =
                "#version 450 core\n"
                "layout(location = 0) in vec2 a_Position;\nlayout(location = 1) in vec2 a_TexCoord;\nout vec2 v_UV;\n"
                "void main() { v_UV = a_TexCoord; gl_Position = vec4(a_Position, 0.0, 1.0); }\n";
            const std::string fs =
                "#version 450 core\nin vec2 v_UV;\nlayout(location = 0) out vec4 o_Color;\n"
                "uniform sampler2D u_Source;\nuniform sampler2D u_Depth;\nuniform float u_Time;\nuniform vec2 u_Resolution;\nuniform float u_Intensity;\n"
                "#line 1\n" + effect +
                "\nvoid main() { vec4 src = texture(u_Source, v_UV); vec4 fx = Effect(v_UV); o_Color = mix(src, fx, u_Intensity); }\n";
            GLuint v = CompileStage(GL_VERTEX_SHADER, vs, p.Error);
            GLuint fr = v ? CompileStage(GL_FRAGMENT_SHADER, fs, p.Error) : 0;
            if (!v || !fr)
            {
                if (v) glDeleteShader(v);
                CQ_CORE_ERROR("[Full Screen Pass] {0}: {1}", std::filesystem::path(file).filename().string(), p.Error);
                return 0;
            }
            p.Program = glCreateProgram();
            glAttachShader(p.Program, v);
            glAttachShader(p.Program, fr);
            glLinkProgram(p.Program);
            glDeleteShader(v);
            glDeleteShader(fr);
            GLint ok = 0;
            glGetProgramiv(p.Program, GL_LINK_STATUS, &ok);
            if (!ok)
            {
                char log[2048];
                glGetProgramInfoLog(p.Program, sizeof(log), nullptr, log);
                p.Error = log;
                glDeleteProgram(p.Program);
                p.Program = 0;
            }
            return p.Program;
        }
    }

    bool PostProcessStack::RunFullScreenPass(const FullScreenPassEntry& pass, uint32_t source, RenderTarget& target, float time)
    {
        GLuint program = FullScreenProgramFor(pass.Shader);
        if (!program || !source || !target.Framebuffer)
            return false;
        const bool usualDepth = FullScreenPrograms()[SceneSerializer::ResolveAssetPath(pass.Shader)].UsualDepth && GetSceneDepthTexture();
        if (usualDepth)
        {
            auto turn = PostProcess::GetShader("DepthTiles");
            EnsureTarget(m_UsualDepth, m_Width, m_Height, GL_R32F);
            glBindFramebuffer(GL_FRAMEBUFFER, m_UsualDepth.Framebuffer);
            glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
            turn->Bind();
            turn->SetInt("u_Source", 0);
            turn->SetInt("u_Border", 2);   // a copy
            BindTexture(0, GetSceneDepthTexture());
            PostProcess::DrawFullscreenQuad();
        }
        glBindFramebuffer(GL_FRAMEBUFFER, target.Framebuffer);
        glViewport(0, 0, (GLsizei)target.Width, (GLsizei)target.Height);
        glUseProgram(program);
        glBindTextureUnit(0, source);
        glUniform1i(glGetUniformLocation(program, "u_Source"), 0);
        glBindTextureUnit(1, usualDepth ? m_UsualDepth.Texture : GetSceneDepthTexture());
        glUniform1i(glGetUniformLocation(program, "u_Depth"), 1);
        glUniform1f(glGetUniformLocation(program, "u_Time"), time);
        glUniform2f(glGetUniformLocation(program, "u_Resolution"), (float)target.Width, (float)target.Height);
        glUniform1f(glGetUniformLocation(program, "u_Intensity"), pass.Intensity);
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses += 1;
        return true;
    }

    std::string PostProcess::GetFullScreenPassError(const std::string& path)
    {
        auto it = FullScreenPrograms().find(SceneSerializer::ResolveAssetPath(path));
        return it == FullScreenPrograms().end() ? std::string() : it->second.Error;
    }

    void PostProcessStack::ApplyFXAA()
    {
        auto fxaa = PostProcess::GetShader("FXAA");
        if (!Valid(fxaa) || !m_SceneFramebuffer)
            return;
        fxaa->Bind();
        fxaa->SetInt("u_ScreenTexture", 0);
        fxaa->SetFloat2("u_InverseScreenSize", glm::vec2(1.0f / m_Width, 1.0f / m_Height));
        BindTexture(0, GetSceneColorTexture());
        PostProcess::DrawFullscreenQuad();
    }

    void PostProcessStack::ApplySMAA()
    {
        ApplyFXAA();
    }

    void PostProcessStack::ApplyHaloFlare(const glm::vec2& lightScreenPos, const glm::vec3& lightColor,
                                          bool lightVisible, bool haloEnabled, std::shared_ptr<Texture2D> haloTexture,
                                          float haloStrength, bool flareEnabled, float flareStrength,
                                          const std::vector<Scene::FlareElement>& flareElements)
    {
        auto shader = PostProcess::GetShader("HaloFlare");
        if (!Valid(shader) || !m_SceneFramebuffer || (!haloEnabled && !flareEnabled))
            return;

        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glDisable(GL_DEPTH_TEST);

        shader->Bind();
        shader->SetInt("u_SceneTexture", 0);
        shader->SetInt("u_DepthTexture", 1);
        shader->SetInt("u_HaloTexture", 2);
        shader->SetInt("u_HasHaloTexture", haloTexture != nullptr ? 1 : 0);
        shader->SetInt("u_HaloEnabled", haloEnabled ? 1 : 0);
        shader->SetFloat("u_HaloStrength", haloStrength);
        shader->SetInt("u_FlareEnabled", flareEnabled ? 1 : 0);
        shader->SetFloat("u_FlareStrength", flareStrength);
        shader->SetFloat2("u_LightScreenPos", lightScreenPos);
        shader->SetFloat3("u_LightColor", lightColor);
        shader->SetInt("u_LightVisible", lightVisible ? 1 : 0);
        shader->SetFloat2("u_ViewportSize", glm::vec2(m_Width, m_Height));

        int elementCount = std::min((int)flareElements.size(), 10);
        shader->SetInt("u_FlareElementCount", elementCount);
        for (int i = 0; i < elementCount; i++)
        {
            std::string idx = "[" + std::to_string(i) + "]";
            shader->SetFloat3("u_FlareColors" + idx, flareElements[i].ColorMultiplier);
            shader->SetFloat("u_FlareSizes" + idx, flareElements[i].Size);
            shader->SetFloat("u_FlareOffsets" + idx, flareElements[i].Offset);
            shader->SetFloat("u_FlareIntensities" + idx, flareElements[i].Intensity);
        }

        BindTexture(0, m_LDR.Texture ? m_LDR.Texture : GetSceneColorTexture());
        BindTexture(1, GetSceneDepthTexture());
        if (haloTexture)
            haloTexture->Bind(2);

        PostProcess::DrawFullscreenQuad();
        glDisable(GL_BLEND);
        glActiveTexture(GL_TEXTURE0);
    }
}
