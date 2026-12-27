#pragma once

#ifdef CQ_WEBGPU_ENABLED

#include "Renderer/RHI/GraphicsContext.h"

struct GLFWwindow;

namespace Conqueror
{
    // WebGPU back end: device + surface (WgpuGLCore) and the GL translation layer (WgpuGL). Dawn / wgpu-native on the desktop,
    // the browser on the Web
    class WebGPUContext : public GraphicsContext
    {
    public:
        explicit WebGPUContext(GLFWwindow* windowHandle);
        ~WebGPUContext() override;

        bool Init() override;
        void SwapBuffers() override;
        void SetVSync(bool enabled) override;
        const char* GetName() const override { return "WebGPU"; }
        bool ShowInWindow(GLFWwindow* window, uint32_t texture, WindowProbe* probe) override;
        void ReleaseWindow(GLFWwindow* window) override;

    private:
        GLFWwindow* m_WindowHandle = nullptr;
        bool m_Initialized = false;
    };
}

#endif
