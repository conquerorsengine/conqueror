#pragma once

#ifdef CQ_VULKAN_ENABLED

#include "Renderer/RHI/GraphicsContext.h"

struct GLFWwindow;

namespace Conqueror
{
    // Vulkan back end: device + swap chain (VK::Core) and the GL translation layer (VkGL)
    class VulkanContext : public GraphicsContext
    {
    public:
        explicit VulkanContext(GLFWwindow* windowHandle);
        ~VulkanContext() override;

        bool Init() override;
        void SwapBuffers() override;
        void SetVSync(bool enabled) override;
        const char* GetName() const override { return "Vulkan"; }
        bool ShowInWindow(GLFWwindow* window, uint32_t texture, WindowProbe* probe) override;
        void ReleaseWindow(GLFWwindow* window) override;

    private:
        GLFWwindow* m_WindowHandle = nullptr;
        bool m_Initialized = false;
    };
}

#endif
