#include "DynamicResolution.h"

#include "Renderer/RHI/RendererAPI.h"

#include <glad/glad.h>

#include <algorithm>
#include <cmath>

namespace Conqueror::DynamicResolution
{
    namespace
    {
        constexpr int kRing = 4;                 // query pairs in flight (the results come 2-3 frames later)
        constexpr float kStep = 0.05f;           // the scale moves on a 5 % grid: few distinct target sizes (every change rebuilds the targets)
        constexpr int kCooldownFrames = 90;      // frames between two changes
        constexpr int kWarmupFrames = 45;        // measured frames before the first decision

        struct State
        {
            bool Enabled = true;
            bool Supported = false, Checked = false;
            float TargetMs = 0.0f;               // 0: 60 FPS (15.5 ms)
            float MinScale = 0.35f;
            float Scale = 1.0f;
            float Ema = 0.0f;
            float Recent[15] = {};               // the last measured frames: the decision uses their median, so a hitch (a shader compiled on the draw thread, a stall of the window) is not taken for the GPU's load
            int RecentCount = 0, RecentIndex = 0;
            float Peak = 0.0f;                   // the recent worst frame (decays): the scale climbs only when even that fits, so an idle Scene view that draws every 45th frame does not climb and fall again
            int Measured = 0, SinceChange = 0;
            uint32_t Queries[kRing][2] = {};
            bool InFlight[kRing] = {};
            int WriteIndex = 0, ReadIndex = 0;
            bool Open = false;                   // between BeginFrame and EndFrame
        };

        State& S()
        {
            static State s;
            return s;
        }

        bool Supported()
        {
            State& s = S();
            if (!s.Checked)
            {
                s.Checked = true;
                s.Supported = RendererAPI::GetAPI() == RendererAPI::API::OpenGL && glQueryCounter != nullptr && glGenQueries != nullptr &&
                              glGetQueryObjectui64v != nullptr && glGetQueryObjectiv != nullptr;
                if (s.Supported)
                    for (auto& pair : s.Queries)
                        glGenQueries(2, pair);
            }
            return s.Supported;
        }

        float TargetMs()
        {
            const float t = S().TargetMs;
            return t > 0.5f ? t : 15.5f;
        }
    }

    float NextScale(float scale, float gpuMs, float targetMs, float minScale)
    {
        minScale = std::clamp(minScale, 0.33f, 1.0f);
        if (gpuMs <= 0.0f || targetMs <= 0.0f)
            return scale;
        // The cost follows the pixel count (the square of the scale) apart from a fixed part; the step aims a little under the target
        const float over = gpuMs / targetMs;
        float next = scale;
        if (over > 1.06f)
            next = scale * std::sqrt(0.92f / over);
        else if (scale < 0.999f && over < 0.72f)
            next = scale * std::sqrt(0.88f / over);
        else
            return scale;
        next = std::floor(next / kStep + 1e-4f) * kStep;   // down to the grid
        if (over < 1.0f)
            next = std::max(next, scale + kStep > 1.0f ? 1.0f : scale + kStep);   // climbing: at least one step
        next = std::clamp(next, minScale, 1.0f);
        if (next > 0.975f)
            next = 1.0f;
        return next;
    }

    void BeginFrame()
    {
        State& s = S();
        if (!s.Enabled || !Supported())
            return;
        // A ring slot still waiting for its result: the oldest one is dropped (a stalled driver must not block the frame)
        if (s.InFlight[s.WriteIndex])
            return;
        glQueryCounter(s.Queries[s.WriteIndex][0], GL_TIMESTAMP);
        s.Open = true;
    }

    void EndFrame()
    {
        State& s = S();
        if (!s.Supported)
            return;
        if (s.Open)
        {
            glQueryCounter(s.Queries[s.WriteIndex][1], GL_TIMESTAMP);
            s.InFlight[s.WriteIndex] = true;
            s.WriteIndex = (s.WriteIndex + 1) % kRing;
            s.Open = false;
        }
        // Results that are ready (oldest first)
        while (s.InFlight[s.ReadIndex])
        {
            GLint available = 0;
            glGetQueryObjectiv(s.Queries[s.ReadIndex][1], GL_QUERY_RESULT_AVAILABLE, &available);
            if (!available)
                break;
            GLuint64 t0 = 0, t1 = 0;
            glGetQueryObjectui64v(s.Queries[s.ReadIndex][0], GL_QUERY_RESULT, &t0);
            glGetQueryObjectui64v(s.Queries[s.ReadIndex][1], GL_QUERY_RESULT, &t1);
            s.InFlight[s.ReadIndex] = false;
            s.ReadIndex = (s.ReadIndex + 1) % kRing;
            if (t1 <= t0)
                continue;
            const float ms = (float)((double)(t1 - t0) * 1e-6);
            if (ms > 1000.0f)
                continue;   // a stall / a suspended window, not a frame
            s.Recent[s.RecentIndex] = ms;
            s.RecentIndex = (s.RecentIndex + 1) % 15;
            s.RecentCount = std::min(s.RecentCount + 1, 15);
            {
                float sorted[15];
                std::copy(s.Recent, s.Recent + s.RecentCount, sorted);
                std::sort(sorted, sorted + s.RecentCount);
                s.Ema = sorted[s.RecentCount / 2];   // the median (named Ema from before)
            }
            s.Peak = std::max(ms, s.Peak * 0.985f);
            ++s.Measured;
            ++s.SinceChange;
            // A GPU that is far over the budget (a frame rate of 10-20) does not wait the full cooldown
            const int cooldown = s.Ema > 1.5f * TargetMs() ? kCooldownFrames / 3 : kCooldownFrames;
            if (s.Enabled && s.Measured >= kWarmupFrames && s.SinceChange >= cooldown)
            {
                const float next = NextScale(s.Scale, s.Ema > 1.06f * TargetMs() ? s.Ema : std::max(s.Ema, s.Peak), TargetMs(), s.MinScale);
                if (next != s.Scale)
                {
                    s.Scale = next;
                    s.SinceChange = 0;
                }
            }
        }
    }

    float Scale() { return S().Enabled ? S().Scale : 1.0f; }
    float GpuMs() { return S().Ema; }
    void SetEnabled(bool on)
    {
        State& s = S();
        s.Enabled = on;
        if (!on)
            Reset();
    }
    bool IsEnabled() { return S().Enabled; }
    void SetTargetMs(float ms) { S().TargetMs = std::clamp(ms, 0.0f, 100.0f); }
    float GetTargetMs() { return S().TargetMs; }
    void SetMinScale(float scale) { S().MinScale = std::clamp(scale, 0.33f, 1.0f); }
    float GetMinScale() { return S().MinScale; }
    void Reset()
    {
        State& s = S();
        s.Scale = 1.0f;
        s.Ema = 0.0f;
        s.Peak = 0.0f;
        s.RecentCount = 0;
        s.RecentIndex = 0;
        s.Measured = 0;
        s.SinceChange = 0;
    }
}
