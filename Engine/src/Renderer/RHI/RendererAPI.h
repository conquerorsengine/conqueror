#pragma once

#include "Core/Base/Base.h"
#include <glm/glm.hpp>
#include <memory>
#include <string>

namespace Conqueror
{
    class VertexArray;

    class RendererAPI
    {
    public:
        enum class API
        {
            None = 0,
            OpenGL = 1,
            Vulkan = 2
        };

    public:
        virtual ~RendererAPI() = default;

        virtual void Init() = 0;
        virtual void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) = 0;
        virtual void SetClearColor(const glm::vec4& color) = 0;
        virtual void Clear() = 0;

        virtual void DrawIndexed(const std::shared_ptr<VertexArray>& vertexArray, uint32_t indexCount = 0) = 0;
        virtual void DrawLines(const std::shared_ptr<VertexArray>& vertexArray, uint32_t vertexCount) = 0;

        virtual void SetLineWidth(float width) = 0;

        static API GetAPI() { return s_API; }
        static std::unique_ptr<RendererAPI> Create();

        // Graphics back end. The resource classes (OpenGL*) are used on both back ends: the Vulkan back
        // end is a layer translating GL calls into Vulkan (VkGL). Must be chosen before the window is
        // created.
        enum class Backend
        {
            OpenGL = 0,
            Vulkan = 1,
            Direct3D11 = 2,
            Direct3D12 = 3,
            Metal = 4,
            WebGPU = 5
        };
        static Backend GetBackend() { return s_Backend; }
        static void SetBackend(Backend backend) { s_Backend = backend; }
        static const char* GetBackendName(Backend backend);
        static const char* GetBackendName() { return GetBackendName(s_Backend); }
        static bool IsBackendCompiled(Backend backend);
        // Priority: the command line (--vulkan / --d3d11 / --d3d12 / --metal / --opengl / --renderer <name>) > the CQ_RENDERER environment
        // variable > the requested one ("Auto" / "OpenGL" / "Vulkan" / "Direct3D11" / "Direct3D12" / "Metal"). Auto: Direct3D 11 on Windows, Metal
        // on macOS, OpenGL elsewhere.
        static Backend ResolveBackend(int argc, char** argv, const std::string& requested);
        static bool ParseBackend(const std::string& name, Backend& out);
        // Description of the active GPU (GL_RENDERER; on Vulkan the device name + API version)
        static std::string GetDeviceDescription();
        // What the translation layer sent to the driver since the start (Direct3D 11; Valid = false elsewhere): for the Performance Report
        struct DriverCalls
        {
            bool Valid = false;
            uint64_t Draws = 0, StateCalls = 0, TargetChanges = 0, BufferWrites = 0, BufferBytes = 0;
            // Time inside the driver's calls while timing is on: buffer writes, bindings, draws; the part in calls over 0.3 ms is waiting for the GPU
            double Ms[3] = {}, WaitMs[3] = {};
        };
        static DriverCalls GetDriverCalls();
        static void SetDriverCallTiming(bool on);

    private:
        static API s_API;
        static Backend s_Backend;
    };
}
