#pragma once

#ifdef CQ_VULKAN_ENABLED

#include "VulkanLoader.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

struct GLFWwindow;

namespace Conqueror
{
    struct WindowProbe;
}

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
        // A further window of the program: src (row 0 = bottom, VK_NULL_HANDLE: black) is shown in it with the next submission. Its display is never waited
        // for: false while no picture of it is free. probe: the shown picture is measured (submits and waits, tests)
        bool ShowInWindow(GLFWwindow* window, VkImage src, uint32_t srcWidth, uint32_t srcHeight, WindowProbe* probe);
        // Before the window is destroyed (the GPU must be idle: FlushAndWait)
        void ReleaseWindow(GLFWwindow* window);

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
        VkExtent2D SwapExtent() const { return m_Main.Extent; }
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
        // A window's surface and swap chain
        struct WindowTarget
        {
            GLFWwindow* Window = nullptr;
            VkSurfaceKHR Surface = VK_NULL_HANDLE;
            VkSwapchainKHR Swapchain = VK_NULL_HANDLE;
            VkExtent2D Extent{ 0, 0 };
            std::vector<VkImage> Images;
            std::vector<VkSemaphore> Finished;                 // per swap chain image: its drawing is done
            VkSemaphore Available[kFramesInFlight] = {};       // per frame: the acquired image may be written
            bool Dirty = false;
            bool BlueFirst = true;      // the pictures of the swap chain: B, G, R, A (else R, G, B, A)
            bool Readable = false;                             // the images can be copied from (the test's measurement)
        };
        struct ShownImage
        {
            WindowTarget* Target = nullptr;
            uint32_t Image = 0;
        };
        void CreateSemaphores(WindowTarget& t);
        bool CreateSwapchain(WindowTarget& t, std::string& error);
        void DestroySwapchain(WindowTarget& t);
        void DestroyTarget(WindowTarget& t);
        // The target's swap chain fits the window (rebuilt when not; submits and waits then)
        void FitSwapchain(WindowTarget& t);
        // The next image of the target, src copied into it (flipped vertically) and shown with the next submission; false: none is free
        bool CopyToTarget(WindowTarget& t, VkImage src, uint32_t srcWidth, uint32_t srcHeight, uint64_t timeout, VkBuffer readback);
        // The recorded commands go to the GPU, then the windows' images that are in them are presented
        void Submit(Frame& f);
        void BeginFrame();
        void RetireFrame(Frame& f);

        GLFWwindow* m_Window = nullptr;
        VkInstance m_Instance = VK_NULL_HANDLE;
        VkDebugUtilsMessengerEXT m_Messenger = VK_NULL_HANDLE;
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

        WindowTarget m_Main;
        std::vector<std::unique_ptr<WindowTarget>> m_Windows;   // the further windows (ShowInWindow)
        std::vector<ShownImage> m_Shown;                        // acquired and written in the commands being recorded
        bool m_VSync = true;

        Frame m_Frames[kFramesInFlight];
        uint32_t m_FrameIndex = 0;
        bool m_InFrame = false;
        uint64_t m_Serial = 0;
        uint64_t m_CompletedSerial = 0;
        uint64_t m_FrameNumber = 0;
    };
}

#endif
