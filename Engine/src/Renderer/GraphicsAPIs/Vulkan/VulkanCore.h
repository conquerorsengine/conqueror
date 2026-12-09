#pragma once

#ifdef CQ_VULKAN_ENABLED

#include "VulkanLoader.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct GLFWwindow;

namespace Conqueror::VK
{
    constexpr uint32_t kFramesInFlight = 2;

    // A persistently mapped ring buffer per frame (vertex / index / uniform data, uploads)
    struct RingChunk
    {
        VkBuffer Buffer = VK_NULL_HANDLE;
        VkDeviceMemory Memory = VK_NULL_HANDLE;
        uint8_t* Mapped = nullptr;
        VkDeviceSize Size = 0;
        VkDeviceSize Offset = 0;
    };

    struct RingAlloc
    {
        VkBuffer Buffer = VK_NULL_HANDLE;
        VkDeviceSize Offset = 0;
        uint8_t* Ptr = nullptr;
    };

    // Functions in the Vulkan 1.3 core: loaded from their KHR / EXT counterparts on 1.2 drivers (MoltenVK
    // included)
    struct Dispatch
    {
        PFN_vkCmdBeginRendering CmdBeginRendering = nullptr;
        PFN_vkCmdEndRendering CmdEndRendering = nullptr;
        PFN_vkCmdSetCullMode CmdSetCullMode = nullptr;
        PFN_vkCmdSetFrontFace CmdSetFrontFace = nullptr;
        PFN_vkCmdSetDepthTestEnable CmdSetDepthTestEnable = nullptr;
        PFN_vkCmdSetDepthWriteEnable CmdSetDepthWriteEnable = nullptr;
        PFN_vkCmdSetDepthCompareOp CmdSetDepthCompareOp = nullptr;
        PFN_vkCmdSetStencilTestEnable CmdSetStencilTestEnable = nullptr;
        PFN_vkCmdSetStencilOp CmdSetStencilOp = nullptr;
        PFN_vkCmdSetDepthBiasEnable CmdSetDepthBiasEnable = nullptr;   // baked into the pipeline otherwise
        PFN_vkResetQueryPool ResetQueryPool = nullptr;
        PFN_vkCmdDrawIndirectCount CmdDrawIndirectCount = nullptr;                 // 1.2 / VK_KHR_draw_indirect_count (307)
        PFN_vkCmdDrawIndexedIndirectCount CmdDrawIndexedIndirectCount = nullptr;
    };
    extern Dispatch g_Fn;

    struct Frame
    {
        VkCommandBuffer Cmd = VK_NULL_HANDLE;
        VkFence Fence = VK_NULL_HANDLE;
        VkSemaphore ImageAvailable = VK_NULL_HANDLE;
        std::vector<RingChunk> Chunks;          // the first piece persistent, the overflows deleted when the frame ends
        std::vector<std::function<void()>> Deletions;
        uint64_t Serial = 0;                    // the global counter that started this frame
    };

    // Vulkan device + swap chain + frames. The GL translation layer (VkGL) runs on top of it.
    class Core
    {
    public:
        static Core& Get();

        bool Init(GLFWwindow* window, std::string& error);
        void Shutdown();
        bool IsInitialized() const { return m_Device != VK_NULL_HANDLE; }

        // Frame flow
        VkCommandBuffer BeginFrameIfNeeded();
        VkCommandBuffer Cmd() { return BeginFrameIfNeeded(); }
        bool InFrame() const { return m_InFrame; }
        // Submit the commands and wait for the GPU to finish (for a read-back); recording continues with a new
        // command buffer
        void FlushAndWait();
        // End of frame: copy the src image into the swap chain (flipped vertically) and present
        void Present(VkImage src, uint32_t srcWidth, uint32_t srcHeight);
        void SetVSync(bool enabled);
        void OnResize();

        RingAlloc AllocRing(VkDeviceSize size, VkDeviceSize alignment);
        void DeferDelete(std::function<void()> fn);
        uint64_t FrameSerial() const { return m_Serial; }            // submission (batch) counter
        uint64_t CompletedSerial() const { return m_CompletedSerial; }
        uint64_t FrameNumber() const { return m_FrameNumber; }       // increments per BeginFrame
        uint32_t FrameSlot() const { return m_FrameIndex; }

        uint32_t FindMemoryType(uint32_t typeBits, VkMemoryPropertyFlags props) const;
        bool CreateBuffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props, VkBuffer& buffer, VkDeviceMemory& memory, void** mapped);
        bool CreateImage(const VkImageCreateInfo& info, VkImage& image, VkDeviceMemory& memory);

        // Image barrier: the GENERAL layout for all resources; coarse access ordering (all commands)
        void FullBarrier(VkCommandBuffer cmd);
        void TransitionToGeneral(VkCommandBuffer cmd, VkImage image, VkImageAspectFlags aspect, uint32_t levels, uint32_t layers, VkImageLayout from);

        VkInstance Instance() const { return m_Instance; }
        VkPhysicalDevice Physical() const { return m_Physical; }
        VkDevice Device() const { return m_Device; }
        VkQueue Queue() const { return m_Queue; }
        uint32_t QueueFamily() const { return m_QueueFamily; }
        const VkPhysicalDeviceProperties& Properties() const { return m_Props; }
        const VkPhysicalDeviceFeatures& Features() const { return m_EnabledFeatures; }
        VkFormat DepthStencilFormat() const { return m_DepthStencilFormat; }
        bool SupportsD24S8() const { return m_D24S8; }
        VkExtent2D SwapExtent() const { return m_SwapExtent; }
        uint32_t FramebufferWidth() const;
        uint32_t FramebufferHeight() const;
        const std::string& DeviceName() const { return m_DeviceName; }
        VkPipelineCache PipelineCache() const { return m_PipelineCache; }
        uint32_t ApiVersion() const { return m_ApiVersion; }
        bool HasDynamicDepthBiasEnable() const { return g_Fn.CmdSetDepthBiasEnable != nullptr; }
        bool HasDrawIndirectCount() const { return m_DrawIndirectCount && g_Fn.CmdDrawIndexedIndirectCount && g_Fn.CmdDrawIndirectCount; }
        // 323: VK_EXT_debug_utils enabled on the instance (for object names)
        bool HasDebugUtils() const { return m_DebugUtils; }
        bool IsInFrame() const { return m_InFrame; }
        bool IsPortability() const { return m_Portability; }
        // 316: hardware ray queries (VK_KHR_acceleration_structure + VK_KHR_ray_query, buffer device address). CQ_RAY_QUERY=0 turns
        // them off
        bool HasRayQuery() const { return m_RayQuery && vkCreateAccelerationStructureKHR && vkCmdBuildAccelerationStructuresKHR && vkGetBufferDeviceAddress; }
        bool RayQueryEnabled() const { return m_RayQuery; }


    private:
        bool CreateSwapchain(std::string& error);
        void DestroySwapchain();
        void BeginFrame();
        void RetireFrame(Frame& f);

        GLFWwindow* m_Window = nullptr;
        VkInstance m_Instance = VK_NULL_HANDLE;
        VkDebugUtilsMessengerEXT m_Messenger = VK_NULL_HANDLE;
        VkSurfaceKHR m_Surface = VK_NULL_HANDLE;
        VkPhysicalDevice m_Physical = VK_NULL_HANDLE;
        VkDevice m_Device = VK_NULL_HANDLE;
        VkQueue m_Queue = VK_NULL_HANDLE;
        uint32_t m_QueueFamily = 0;
        VkPhysicalDeviceProperties m_Props{};
        VkPhysicalDeviceMemoryProperties m_MemProps{};
        VkPhysicalDeviceFeatures m_EnabledFeatures{};
        bool m_DrawIndirectCount = false;
        bool m_RayQuery = false;
        bool m_DebugUtils = false;
        VkFormat m_DepthStencilFormat = VK_FORMAT_D32_SFLOAT_S8_UINT;
        uint32_t m_ApiVersion = 0;
        bool m_Portability = false;
        bool m_D24S8 = false;
        std::string m_DeviceName;
        VkCommandPool m_Pool = VK_NULL_HANDLE;
        VkPipelineCache m_PipelineCache = VK_NULL_HANDLE;

        VkSwapchainKHR m_Swapchain = VK_NULL_HANDLE;
        VkFormat m_SwapFormat = VK_FORMAT_B8G8R8A8_UNORM;
        VkExtent2D m_SwapExtent{ 0, 0 };
        std::vector<VkImage> m_SwapImages;
        std::vector<VkSemaphore> m_RenderFinished;   // per swap chain image
        bool m_VSync = true;
        bool m_SwapchainDirty = false;

        Frame m_Frames[kFramesInFlight];
        uint32_t m_FrameIndex = 0;
        bool m_InFrame = false;
        uint64_t m_Serial = 0;
        uint64_t m_CompletedSerial = 0;
        uint64_t m_FrameNumber = 0;
    };
}

#endif
