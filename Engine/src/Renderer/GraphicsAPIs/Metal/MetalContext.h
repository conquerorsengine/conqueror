#pragma once

#ifdef CQ_METAL_ENABLED

#include "Renderer/RHI/GraphicsContext.h"

struct GLFWwindow;

namespace Conqueror
{
    // Metal back end: device + swap chain (DX::Core) and the GL translation layer (DxGL)
    class MetalContext : public GraphicsContext
    {
    public:
        explicit MetalContext(GLFWwindow* windowHandle);
        ~MetalContext() override;

        bool Init() override;
        void SwapBuffers() override;
        void SetVSync(bool enabled) override;
        const char* GetName() const override { return "Metal"; }

    private:
        GLFWwindow* m_WindowHandle = nullptr;
        bool m_Initialized = false;
    };
}

#endif
