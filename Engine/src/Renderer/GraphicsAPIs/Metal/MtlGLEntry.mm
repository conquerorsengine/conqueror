#ifdef CQ_METAL_ENABLED

// The GL entry points of the Metal translation layer: the back-end-independent front end (GLEmu/GLFrontEnd.inl) +
// Metal hooks.

#include "MtlGL.h"
#include "../GLEmu/GLShaderUtil.h"
#include "Core/Logging/Log.h"
#include "Renderer/ShaderCompiler/ShaderCompiler.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string>
#include <utility>

namespace Conqueror::MtlGL
{
    using MTL::Core;

#include "../GLEmu/GLFrontEnd.inl"

    void ReleaseDrawHelpers();   // MtlGLDraw.mm

    namespace
    {
        Limits s_Limits;
        constexpr uint32_t kVisibilitySlots = 4096;
    }

    bool Live() { return Ctx().Live; }

    const Limits& GetLimits() { return s_Limits; }

    uint32_t ClampSamples(GLsizei samples, bool depth)
    {
        (void)depth;
        id<MTLDevice> dev = Core::Get().Device();
        uint32_t s = 1;
        for (uint32_t n = 2; n <= (uint32_t)std::max(1, samples) && n <= 8; n *= 2)
        {
            if (![dev supportsTextureSampleCount:n])
                break;
            s = n;
        }
        return s;
    }

    // Metal has no GPU timestamps between commands: CPU time (the profiler chart shows the CPU side)
    void WriteTimestamp(QueryObject& q)
    {
        q.Ns = Core::NowNs();
        q.Written = true;
    }

    bool ReadTimestamp(QueryObject& q, bool wait, uint64_t& ns)
    {
        (void)wait;
        ns = q.Ns;
        return true;
    }

    void BeginOcclusion(QueryObject& q)
    {
        auto& c = Ctx();
        q.Slots.clear();
        q.Frame = Core::Get().FrameSerial();
        c.ActiveOcclusion = &q;
        c.OcclusionEpoch = 0;   // the slot opens on the first draw (MtlGLDraw)
    }

    void EndOcclusion(QueryObject& q)
    {
        auto& c = Ctx();
        auto& core = Core::Get();
        if (c.ActiveOcclusion == &q && c.OcclusionEpoch == core.EncoderEpoch() && core.RenderEncoder())
            [core.RenderEncoder() setVisibilityResultMode:MTLVisibilityResultModeDisabled offset:0];
        c.ActiveOcclusion = nullptr;
        c.OcclusionEpoch = 0;
    }

    bool ReadOcclusion(QueryObject& q, bool wait, uint64_t& samples)
    {
        auto& c = Ctx();
        auto& core = Core::Get();
        samples = 0;
        if (!c.Visibility || q.Slots.empty())
            return true;
        if (q.Frame > core.CompletedFrame())
        {
            if (!wait)
                return false;
            EndRendering();
            core.Flush();   // when the next command buffer finishes, the earlier ones have finished too
        }
        const auto* counts = (const uint64_t*)[c.Visibility contents];
        for (uint32_t slot : q.Slots)
            samples += counts[slot];
        return true;
    }

    // From Draw: open the active query's slot in this encoder
    void OcclusionBeforeDraw(id<MTLRenderCommandEncoder> enc)
    {
        auto& c = Ctx();
        auto& core = Core::Get();
        if (!c.ActiveOcclusion || !c.Visibility || c.OcclusionEpoch == core.EncoderEpoch())
            return;
        const uint32_t slot = c.NextVisibilitySlot;
        c.NextVisibilitySlot = (c.NextVisibilitySlot + 1) % kVisibilitySlots;
        ((uint64_t*)[c.Visibility contents])[slot] = 0;
        [enc setVisibilityResultMode:MTLVisibilityResultModeCounting offset:slot * 8];
        c.ActiveOcclusion->Slots.push_back(slot);
        c.OcclusionEpoch = core.EncoderEpoch();
    }

    bool Install(std::string& error)
    {
        auto& c = Ctx();
        auto& core = Core::Get();
        if (!core.IsInitialized())
        {
            error = "Metal device is not initialized";
            return false;
        }
        c.Vendor = "Apple";
        c.Renderer = core.DeviceName() + " (Metal)";
        c.Version = "4.6.0 Conqueror MtlGL";
        c.Extensions = { "GL_ARB_clip_control", "GL_ARB_direct_state_access", "GL_ARB_texture_storage", "GL_ARB_texture_filter_anisotropic",
                         "GL_EXT_texture_filter_anisotropic" };
        // 307: compute shaders (MSL kernels, a compute encoder): NIS, CMAA2, FSR 2, ray tracing, GPU particles
        s_Limits.Compute = true;
        for (const char* e : { "GL_ARB_compute_shader", "GL_ARB_shader_image_load_store", "GL_ARB_shader_storage_buffer_object" })
            c.Extensions.push_back(e);
        // Image atomics only with texture atomics (Metal 3.1, Apple7+ / Mac2); otherwise CMAA 2 / FSR 2 cannot be
        // used
        if (core.SupportsTextureAtomics())
            c.Extensions.push_back("GL_CQ_image_atomics");
        s_Limits.MaxTextureSize = 16384;
        s_Limits.MaxCubeMapSize = 16384;
        s_Limits.MaxTextureUnits = 31;
        // Metal binds at most 16 samplers (without argument buffers) and 31 textures per stage. The engine's lighting textures (BRDF
        // LUT, IBL / reflection probe cubes, APV, planar reflection, Ray Traced GI atlases) share common samplers with fixed state
        // (GLEmu::GroupEngineSamplers): PBR / Terrain sample all features with 9 - 10 samplers (the previous 16-texture budget turned
        // off the reflection probe, APV, planar reflection and dynamic GI). The 2D batch draw has 30 slots + the light texture (31
        // textures)
        ShaderCompiler::SetTextureBudget16(false);
        ShaderCompiler::Set2DSamplerGroup(GLEmu::kSamplerGroup);   // the 2D batch draw: a sampler per four texture slots
        ShaderCompiler::Set2DTextureSlots(30);
        s_Limits.MaxVertexAttribs = 16;
        s_Limits.MaxUniformBufferBindings = MTL::kMaxConstantBuffers;
        s_Limits.MaxUniformBlockSize = 65536;
        s_Limits.UniformBufferAlignment = 256;
        s_Limits.MaxColorAttachments = 8;
        s_Limits.MaxViewport[0] = s_Limits.MaxViewport[1] = 16384;
        s_Limits.MaxAnisotropy = 16.0f;
        s_Limits.LineWidthRange[0] = s_Limits.LineWidthRange[1] = 1.0f;
        s_Limits.VideoMemoryKB = (int32_t)std::min<uint64_t>(core.VideoMemory() / 1024, 0x7FFFFFFF);

        // Disabled attributes: the GL default (0,0,0,1) — float and integer versions
        const float fdef[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        const int32_t idef[4] = { 0, 0, 0, 1 };
        uint8_t defaults[32];
        std::memcpy(defaults, fdef, 16);
        std::memcpy(defaults + 16, idef, 16);
        c.NullVertexBuffer = [core.Device() newBufferWithBytes:defaults length:sizeof(defaults) options:MTLResourceStorageModeShared];
        c.ZeroConstants = [core.Device() newBufferWithLength:65536 options:MTLResourceStorageModeShared];
        if (!c.NullVertexBuffer || !c.ZeroConstants)
        {
            error = "Cannot create the default vertex attribute / constant buffers";
            return false;
        }
        std::memset([c.ZeroConstants contents], 0, 65536);
        c.Visibility = [core.Device() newBufferWithLength:kVisibilitySlots * 8 options:MTLResourceStorageModeShared];

        c.Live = true;
        const uint8_t black[4] = { 0, 0, 0, 255 };
        const int32_t zero = 0;
        c.NullTexture2D = MakeInternalTexture(GL_TEXTURE_2D, GL_RGBA8, black, GL_RGBA, GL_UNSIGNED_BYTE);
        c.NullTextureCube = MakeInternalTexture(GL_TEXTURE_CUBE_MAP, GL_RGBA8, black, GL_RGBA, GL_UNSIGNED_BYTE);
        c.NullTextureInt = MakeInternalTexture(GL_TEXTURE_2D, GL_R32I, &zero, GL_RED_INTEGER, GL_INT);

        c.DefaultFB.Color[0].Texture = 0xFFFFFFF0u;
        c.DefaultFB.Depth.Texture = 0xFFFFFFF1u;
        c.DefaultFB.Stencil.Texture = 0xFFFFFFF1u;
        c.DefaultFB.ReadBuffer = GL_COLOR_ATTACHMENT0;
        BeginFrameResources();
        const GLint w = (GLint)c.BackColor.Width, h = (GLint)c.BackColor.Height;
        c.S.Viewport[2] = c.S.Scissor[2] = w;
        c.S.Viewport[3] = c.S.Scissor[3] = h;

        if (!gladLoadGLLoader((GLADloadproc)&GetProc))
        {
            error = "glad could not load the GL translation layer";
            return false;
        }
        CQ_CORE_INFO("[MtlGL] GL 4.6 translation layer ready on {0} ({1} unimplemented entry points stubbed)", core.DeviceName(), g_StubCount);
        InstallRayQuery();
        return true;
    }

    void Shutdown()
    {
        auto& c = Ctx();
        auto& core = Core::Get();
        if (!core.IsInitialized())
            return;
        EndRendering();
        core.Flush();
        ShutdownRayQuery();
        c.Live = false;
        for (auto& [n, t] : c.Textures) DestroyTextureImage(*t);
        for (auto& [n, t] : c.Renderbuffers) DestroyTextureImage(*t);
        for (auto& t : c.InternalTextures) DestroyTextureImage(*t);
        DestroyTextureImage(c.BackColor);
        DestroyTextureImage(c.BackDepth);
        for (auto& [n, b] : c.Buffers) ReleaseBuffer(*b);
        for (auto& [n, p] : c.Programs) DestroyProgram(*p);
        ReleaseDrawHelpers();
        c.NullVertexBuffer = nil;
        c.ZeroConstants = nil;
        c.Visibility = nil;
        c.ActiveOcclusion = nullptr;
        c.SamplerCache.clear();
        c.Textures.clear();
        c.Renderbuffers.clear();
        c.InternalTextures.clear();
        c.Buffers.clear();
        c.Programs.clear();
        c.ShaderObjects.clear();
        c.QueryObjects.clear();
        c.NullTexture2D = c.NullTextureCube = c.NullTextureInt = nullptr;
    }
}

#endif
