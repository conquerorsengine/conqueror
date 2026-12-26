#include "FSR2Upscaler.h"

#include "FSR2GL.h"
#include "Core/Logging/Log.h"
#include "Core/Profiling/FrameProfiler.h"

#include <glad/glad.h>

#include <algorithm>
#include <string>
#include <vector>

namespace Conqueror
{
    struct FSR2Upscaler::State
    {
        FfxFsr2Context Context{};
        std::vector<uint8_t> Scratch;
        bool Created = false;
        bool Failed = false;
        bool LoggedDispatchError = false;
        uint32_t RenderW = 0, RenderH = 0, DisplayW = 0, DisplayH = 0;
    };

    namespace
    {
        void OnMessage(FfxFsr2MsgType type, const wchar_t* message)
        {
            std::string s;   // (its messages are plain English text)
            for (const wchar_t* c = message; c && *c; ++c)
                s += (char)*c;
            if (type == FFX_FSR2_MESSAGE_TYPE_ERROR)
                CQ_CORE_ERROR("FSR 2: {0}", s);
            else
                CQ_CORE_WARN("FSR 2: {0}", s);
        }
    }

    FSR2Upscaler::FSR2Upscaler() : m_State(std::make_unique<State>()) {}

    FSR2Upscaler::~FSR2Upscaler()
    {
        Destroy();
    }

    bool FSR2Upscaler::HasFailed() const
    {
        return m_State->Failed;
    }

    uint32_t FSR2Upscaler::HistoryTexture() const
    {
        return m_State->Created ? FSR2GL::GetHistoryTexture(m_State->Scratch.data()) : 0;
    }

    void FSR2Upscaler::Destroy()
    {
        if (m_State && m_State->Created)
        {
            ffxFsr2ContextDestroy(&m_State->Context);
            m_State->Created = false;
        }
    }

    glm::vec2 FSR2Upscaler::JitterOffset(uint32_t frameIndex, uint32_t renderWidth, uint32_t displayWidth)
    {
        const int32_t phases = std::max(ffxFsr2GetJitterPhaseCount((int32_t)renderWidth, (int32_t)std::max(displayWidth, renderWidth)), 1);
        float x = 0.0f, y = 0.0f;
        ffxFsr2GetJitterOffset(&x, &y, (int32_t)(frameIndex % (uint32_t)phases), phases);
        return { x, y };
    }

    uint32_t FSR2Upscaler::JitterPhaseCount(uint32_t renderWidth, uint32_t displayWidth)
    {
        return (uint32_t)std::max(ffxFsr2GetJitterPhaseCount((int32_t)renderWidth, (int32_t)std::max(displayWidth, renderWidth)), 1);
    }

    bool FSR2Upscaler::Dispatch(const Params& p)
    {
        State& s = *m_State;
        if (s.Failed)
            return false;
        if (s.Created && (s.RenderW != p.RenderWidth || s.RenderH != p.RenderHeight || s.DisplayW != p.DisplayWidth || s.DisplayH != p.DisplayHeight))
            Destroy();
        bool reset = p.Reset;
        if (!s.Created)
        {
            s.Scratch.assign(FSR2GL::GetScratchMemorySize(), 0);
            FfxFsr2ContextDescription desc{};
            if (FSR2GL::GetInterface(&desc.callbacks, s.Scratch.data(), s.Scratch.size(), "Engine/src/Shaders/Include/ThirdParty/FSR2") != FFX_OK)
            {
                s.Failed = true;
                return false;
            }
            // LDR (tone-mapped) input, unjittered motion vectors at the internal resolution, standard (not reversed) depth. Auto
            // exposure off (exposure 1): the input is already tone-mapped. With it on, FSR 2 computed the thin-detail locks and
            // the luminance history with its own measured exposure, and even when still, thin lines / stair edges blinked with
            // the 8-frame jitter cycle
            desc.flags = 0;
            desc.maxRenderSize = { p.RenderWidth, p.RenderHeight };
            desc.displaySize = { p.DisplayWidth, p.DisplayHeight };
            desc.device = (FfxDevice)(uintptr_t)1;
            desc.fpMessage = OnMessage;
            CQ_PROFILE_SAMPLE("Render.FSR2.CreateContext", Rendering);
            const FfxErrorCode e = ffxFsr2ContextCreate(&s.Context, &desc);
            if (e != FFX_OK)
            {
                CQ_CORE_ERROR("FSR 2: context creation failed (0x{0:x}); falling back to FSR 1", (uint32_t)e);
                s.Failed = true;
                return false;
            }
            s.Created = true;
            s.RenderW = p.RenderWidth;
            s.RenderH = p.RenderHeight;
            s.DisplayW = p.DisplayWidth;
            s.DisplayH = p.DisplayHeight;
            reset = true;
        }
        FfxFsr2DispatchDescription d{};
        d.commandList = (FfxCommandList)(uintptr_t)1;
        d.color = FSR2GL::GetTextureResource(p.Color, p.RenderWidth, p.RenderHeight, p.ColorFormat, L"FSR2_InputColor");
        d.depth = FSR2GL::GetTextureResource(p.Depth, p.RenderWidth, p.RenderHeight, p.DepthFormat, L"FSR2_InputDepth", true);
        d.motionVectors = FSR2GL::GetTextureResource(p.Motion, p.RenderWidth, p.RenderHeight, GL_RG16F, L"FSR2_InputMotionVectors");
        if (p.Reactive)
            d.reactive = FSR2GL::GetTextureResource(p.Reactive, p.RenderWidth, p.RenderHeight, GL_R8, L"FSR2_InputReactive");
        if (p.Composition)
            d.transparencyAndComposition = FSR2GL::GetTextureResource(p.Composition, p.RenderWidth, p.RenderHeight, GL_R8, L"FSR2_InputTransparencyAndComposition");
        d.output = FSR2GL::GetTextureResource(p.Output, p.DisplayWidth, p.DisplayHeight, p.OutputFormat, L"FSR2_Output");
        d.output.state = FFX_RESOURCE_STATE_UNORDERED_ACCESS;
        d.jitterOffset = { p.JitterPixels.x, p.JitterPixels.y };
        d.motionVectorScale = { (float)p.RenderWidth, (float)p.RenderHeight };   // texture uv units -> FSR 2 constant 1
        d.renderSize = { p.RenderWidth, p.RenderHeight };
        d.enableSharpening = p.Sharpen;
        d.sharpness = std::clamp(p.Sharpness, 0.0f, 1.0f);
        d.cqSharpnessEdge = p.SharpnessEdge < 0.0f ? -1.0f : std::clamp(p.SharpnessEdge, 0.0f, 1.0f);
        d.frameTimeDelta = std::max(p.FrameTimeMs, 0.1f);
        d.preExposure = 1.0f;
        d.reset = reset;
        d.cameraNear = p.Near;
        d.cameraFar = p.Far;
        d.cameraFovAngleVertical = p.FovY;
        d.viewSpaceToMetersFactor = 1.0f;
        const FfxErrorCode e = ffxFsr2ContextDispatch(&s.Context, &d);
        if (e != FFX_OK)
        {
            if (!s.LoggedDispatchError)
                CQ_CORE_ERROR("FSR 2: dispatch failed (0x{0:x})", (uint32_t)e);
            s.LoggedDispatchError = true;
            return false;
        }
        return true;
    }
}
