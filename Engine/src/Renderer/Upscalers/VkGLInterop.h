#pragma once

#include "Core/Base/Base.h"

#ifdef CQ_VULKAN_ENABLED

#include "Renderer/GraphicsAPIs/Vulkan/VulkanLoader.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// OpenGL <-> Vulkan image sharing: for the vendor upscalers that run only on Vulkan / Direct3D (NVIDIA DLSS, Intel XeSS) in an engine
// drawing with OpenGL. A separate Vulkan device is opened on the same GPU as GL (the device UUID matches); images are created in Vulkan
// with exportable memory and imported into GL (GL_EXT_memory_object), and the two APIs are ordered with exported semaphores
// (GL_EXT_semaphore). Linux: file descriptors (OPAQUE_FD), Windows: NT handles (OPAQUE_WIN32).
namespace Conqueror::VkGLInterop
{
    struct Image
    {
        VkImage Handle = VK_NULL_HANDLE;
        VkDeviceMemory Memory = VK_NULL_HANDLE;
        VkImageView View = VK_NULL_HANDLE;
        VkFormat Format = VK_FORMAT_UNDEFINED;
        uint32_t Width = 0, Height = 0;
        uint32_t GLTexture = 0;   // the GL texture using the same memory
        uint32_t GLMemory = 0;    // the GL memory object
    };

    // Extra Vulkan extensions the upscaler wants (e.g. NVSDK_NGX_VULKAN_RequiredExtensions)
    struct Requirements
    {
        std::vector<std::string> InstanceExtensions;
        std::vector<std::string> DeviceExtensions;
        uint32_t ApiVersion = 0;               // 0: Vulkan 1.2
        void* FeatureChain = nullptr;          // vkCreateDevice pNext chain (e.g. xessVKGetRequiredDeviceFeatures)
        // After the physical device is chosen, before the device is created: device-dependent extensions / features (XeSS gives them per
        // device)
        std::function<bool(VkInstance, VkPhysicalDevice, Requirements&, std::string& error)> BeforeDevice;
    };

    // The Vulkan counterpart of the GPU GL uses + the sharing (only on the OpenGL back end; a
    // single instance)
    class Device
    {
    public:
        static Device& Get();

        // Called while the GL context is current. false + the reason if the extensions are missing (GL_EXT_memory_object /
        // semaphore, a Vulkan driver)
        bool Init(const Requirements& extra, std::string& error);
        void Shutdown();
        bool IsReady() const { return m_Device != VK_NULL_HANDLE; }

        bool CreateImage(Image& image, uint32_t width, uint32_t height, VkFormat format, uint32_t glInternalFormat, std::string& error);
        void DestroyImage(Image& image);

        // The images GL wrote pass to Vulkan, record records the commands (images in VK_IMAGE_LAYOUT_GENERAL), then GL waits
        bool Execute(const std::vector<Image*>& images, const std::function<bool(VkCommandBuffer)>& record, std::string& error);
        // Waits for the pending Vulkan work to finish (resizing / shutdown)
        void WaitIdle();
        // GL depth texture (D24S8 / D32F) -> a shared R32F image (upscalers read the depth as a colour image; D24S8 is not on every
        // GPU in Vulkan). The GL state (program, framebuffer, viewport, VAO) is kept
        void CopyDepth(uint32_t glDepthTexture, Image& destination);

        VkInstance Instance() const { return m_Instance; }
        VkPhysicalDevice Physical() const { return m_Physical; }
        VkDevice Handle() const { return m_Device; }
        VkQueue Queue() const { return m_Queue; }
        uint32_t QueueFamily() const { return m_QueueFamily; }
        const std::string& Name() const { return m_Name; }

    private:
        bool CreateSemaphorePair(VkSemaphore& vk, uint32_t& gl, std::string& error);
        bool Transition(Image& image, std::string& error);

        VkInstance m_Instance = VK_NULL_HANDLE;
        VkPhysicalDevice m_Physical = VK_NULL_HANDLE;
        VkDevice m_Device = VK_NULL_HANDLE;
        VkQueue m_Queue = VK_NULL_HANDLE;
        uint32_t m_QueueFamily = 0;
        VkCommandPool m_Pool = VK_NULL_HANDLE;
        static constexpr int kFrames = 2;
        VkCommandBuffer m_Commands[kFrames] = {};
        VkFence m_Fences[kFrames] = {};
        int m_Frame = 0;
        VkSemaphore m_VkReady = VK_NULL_HANDLE, m_VkDone = VK_NULL_HANDLE;   // GL -> Vulkan, Vulkan -> GL
        uint32_t m_GLReady = 0, m_GLDone = 0;
        std::string m_Name;
        VkPhysicalDeviceMemoryProperties m_MemoryProps{};
    };

    // Tests the sharing end to end (without DLSS / XeSS, on every GPU): a pattern is written into a GL texture, Vulkan doubles it, GL
    // reads it back
    CQ_API bool SelfTest(std::string& report);
}

#endif
