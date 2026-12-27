#pragma once

#ifdef CQ_D3D12_ENABLED

#include "Renderer/RHI/GraphicsContext.h"

struct GLFWwindow;

namespace Conqueror
{
    // Direct3D 12 back end: device + swap chain (DX::Core) and the GL translation layer (DxGL)
    class D3D12Context : public GraphicsContext
    {
    public:
        explicit D3D12Context(GLFWwindow* windowHandle);
        ~D3D12Context() override;

        bool Init() override;
        void SwapBuffers() override;
        void SetVSync(bool enabled) override;
        const char* GetName() const override { return "Direct3D 12"; }
        bool ShowInWindow(GLFWwindow* window, uint32_t texture, WindowProbe* probe) override;
        void ReleaseWindow(GLFWwindow* window) override;

    private:
        GLFWwindow* m_WindowHandle = nullptr;
        bool m_Initialized = false;
    };
}

#endif
