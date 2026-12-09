#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <deque>
#include <filesystem>
#include <string>
#include <vector>

namespace Conqueror::Profiling
{
    // The CPU categories in Unity's Profiler (stacked areas in the graph)
    enum class Category : uint8_t
    {
        Other = 0,
        Scripts,
        Physics,
        Animation,
        Rendering,
        Particles,
        Audio,
        UI,
        AI,
        GC,
        Editor,
        VSync,
        Count
    };

    struct Sample
    {
        const char* Name = "";          // persistent (a string literal or Intern)
        uint64_t StartNs = 0;           // from the start of the frame
        uint64_t DurationNs = 0;
        uint32_t Parent = UINT32_MAX;   // the parent sample in the same frame
        uint16_t Depth = 0;
        Category Cat = Category::Other;
    };

    struct GPUSample
    {
        const char* Name = "";
        double StartMs = 0.0;           // from the frame's first GPU timestamp
        double DurationMs = 0.0;
        uint16_t Depth = 0;
    };

    // Per-frame counters (graphs)
    enum class Counter : uint8_t
    {
        DrawCalls = 0,
        Triangles,
        Batches2D,
        Lights,
        TextureMB,
        MeshMB,
        ScriptObjects,
        Entities,
        PhysicsBodies,
        Count
    };

    struct FrameData
    {
        uint64_t Index = 0;
        double CPUMs = 0.0;
        double GPUMs = -1.0;            // < 0: not resolved yet / not supported
        float CategoryMs[(size_t)Category::Count] = {};   // self time per category
        double Counters[(size_t)Counter::Count] = {};
        std::vector<Sample> Samples;
        std::vector<GPUSample> GPUSamples;
    };

    // Main thread frame profiler. While recording is off, a sample costs a single bool check.
    class CQ_API FrameProfiler
    {
    public:
        static constexpr size_t MaxFrames = 300;

        static void BeginFrame();
        static void EndFrame();

        static void BeginSample(const char* name, Category cat = Category::Other);
        static void EndSample();

        // GPU timestamps (GL_TIMESTAMP; may nest, the results resolve 2-3 frames later)
        static void BeginGPUSample(const char* name);
        static void EndGPUSample();

        static void SetCounter(Counter c, double value);

        static bool IsRecording();
        static void SetRecording(bool recording);
        static void Clear();

        static const std::deque<FrameData>& GetFrames();
        static const FrameData* FindFrame(uint64_t index);
        static uint64_t GetCurrentFrameIndex();

        // A persistent copy for temporary strings like script sample names
        static const char* Intern(const std::string& name);

        // chrome://tracing / Perfetto JSON
        static bool ExportChromeTrace(const std::filesystem::path& path);

        static const char* CategoryName(Category c);
        static glm::vec4 CategoryColor(Category c);
        static const char* CounterName(Counter c);

        // Delete the GPU queries at shutdown (while the GL context is still valid)
        static void Shutdown();
    };

    class ScopedSample
    {
    public:
        ScopedSample(const char* name, Category cat) : m_Active(FrameProfiler::IsRecording())
        {
            if (m_Active)
                FrameProfiler::BeginSample(name, cat);
        }
        ~ScopedSample()
        {
            if (m_Active)
                FrameProfiler::EndSample();
        }
        ScopedSample(const ScopedSample&) = delete;
        ScopedSample& operator=(const ScopedSample&) = delete;

    private:
        bool m_Active;
    };

    class ScopedGPUSample
    {
    public:
        explicit ScopedGPUSample(const char* name) : m_Active(FrameProfiler::IsRecording())
        {
            if (m_Active)
                FrameProfiler::BeginGPUSample(name);
        }
        ~ScopedGPUSample()
        {
            if (m_Active)
                FrameProfiler::EndGPUSample();
        }
        ScopedGPUSample(const ScopedGPUSample&) = delete;
        ScopedGPUSample& operator=(const ScopedGPUSample&) = delete;

    private:
        bool m_Active;
    };
}

#define CQ_PROFILE_CONCAT_INNER(a, b) a##b
#define CQ_PROFILE_CONCAT(a, b) CQ_PROFILE_CONCAT_INNER(a, b)
// Example: CQ_PROFILE_SAMPLE("Physics.Step", Physics);
#define CQ_PROFILE_SAMPLE(name, cat) \
    ::Conqueror::Profiling::ScopedSample CQ_PROFILE_CONCAT(cqProfileSample_, __LINE__)(name, ::Conqueror::Profiling::Category::cat)
#define CQ_PROFILE_GPU(name) \
    ::Conqueror::Profiling::ScopedGPUSample CQ_PROFILE_CONCAT(cqProfileGPU_, __LINE__)(name)
