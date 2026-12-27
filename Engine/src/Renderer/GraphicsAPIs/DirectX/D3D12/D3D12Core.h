#pragma once

#ifdef CQ_D3D12_ENABLED

#ifndef NOMINMAX
    #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_5.h>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct GLFWwindow;

namespace Conqueror
{
    struct WindowProbe;
}

namespace Conqueror::DX12
{
    // Roots (a single root signature, the same on every draw): b0..b11 root CBVs, t0..t63 table,
    // s0..s15 table
    constexpr uint32_t kRootCBVs = 12;
    constexpr uint32_t kMaxSRVs = 64;
    constexpr uint32_t kMaxSamplers = 16;
    constexpr uint32_t kRootSRVTable = kRootCBVs;
    constexpr uint32_t kRootSamplerTable = kRootCBVs + 1;
    constexpr uint32_t kMaxUAVs = 8;                     // compute / fragment shader storage images and blocks (307)
    constexpr uint32_t kRootUAVTable = kRootCBVs + 2;

    constexpr uint32_t kFrames = 3;

    struct UploadAlloc
    {
        uint8_t* Cpu = nullptr;
        D3D12_GPU_VIRTUAL_ADDRESS Gpu = 0;
        ID3D12Resource* Resource = nullptr;
        uint64_t Offset = 0;
    };

    struct CpuDescriptor
    {
        D3D12_CPU_DESCRIPTOR_HANDLE Handle{};
        uint32_t Index = UINT32_MAX;
        bool Valid() const { return Index != UINT32_MAX; }
    };

    // A descriptor heap not visible to shaders (fixed size, free list)
    class DescriptorPool
    {
    public:
        bool Init(ID3D12Device* device, D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t count);
        void Shutdown();
        CpuDescriptor Allocate();
        void Free(CpuDescriptor& d);

    private:
        ID3D12DescriptorHeap* m_Heap = nullptr;
        D3D12_CPU_DESCRIPTOR_HANDLE m_Start{};
        uint32_t m_Increment = 0, m_Count = 0, m_Next = 0;
        std::vector<uint32_t> m_FreeList;
        D3D12_DESCRIPTOR_HEAP_TYPE m_Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    };

    // The Direct3D 12 device, command queue, frame ring, upload ring, descriptor heaps and swap chain. The GL
    // translation layer (D12GL) records into a single command list; it is submitted at the end of the frame.
    class Core
    {
    public:
        static Core& Get();

        bool Init(GLFWwindow* window, std::string& error);
        void Shutdown();
        bool IsInitialized() const { return m_Device != nullptr; }

        ID3D12Device* Device() const { return m_Device; }
        ID3D12GraphicsCommandList* List() const { return m_List; }
        ID3D12RootSignature* RootSignature() const { return m_RootSignature; }
        const std::string& DeviceName() const { return m_DeviceName; }
        uint32_t VendorId() const { return m_VendorId; }
        uint64_t VideoMemory() const { return m_VideoMemory; }
        uint32_t FramebufferWidth() const;
        uint32_t FramebufferHeight() const;
        void SetVSync(bool enabled) { m_VSync = enabled; }

        // Submit order: the recorded commands finish when this value is signalled. The frame counter
        // increases on every present.
        uint64_t SubmitSerial() const { return m_NextSerial; }
        uint64_t CompletedSerial() const;
        uint64_t FrameSerial() const { return m_FrameSerial; }
        // Increases every time the command list is reopened (D12GL resets its bound state cache)
        uint64_t ListEpoch() const { return m_ListEpoch; }

        // Submit the recorded commands, wait for the GPU, reopen the list (read-back / ring
        // overflow)
        void Flush();
        // The resource is released when the GPU work finishes
        void DeferRelease(IUnknown* object);

        UploadAlloc AllocUpload(uint64_t size, uint64_t alignment);

        DescriptorPool& Pool(D3D12_DESCRIPTOR_HEAP_TYPE type) { return m_Pools[type]; }
        // A shader-visible CBV/SRV table (from this frame's ring): the source descriptors are copied
        D3D12_GPU_DESCRIPTOR_HANDLE CopyResourceTable(const D3D12_CPU_DESCRIPTOR_HANDLE* source, uint32_t count);
        // Sampler table (a persistent cache per key; emptied when the 2048 limit fills)
        D3D12_GPU_DESCRIPTOR_HANDLE SamplerTable(const D3D12_CPU_DESCRIPTOR_HANDLE* source, uint32_t count, uint64_t key);
        // Initial state: the root signature + the visible heaps (in a new list and after a helper
        // draw)
        void BindRoot();

        // Swap chain: the current back buffer (brought to the RENDER_TARGET state) and present
        ID3D12Resource* BeginBackbuffer(D3D12_CPU_DESCRIPTOR_HANDLE& rtv);
        void Present();
        // A further window of the program: its back buffer to draw into (size in width / height), shown with the next submission. Its display is never
        // waited for. nullptr: nothing can be drawn into it now
        ID3D12Resource* BeginWindow(GLFWwindow* window, D3D12_CPU_DESCRIPTOR_HANDLE& rtv, uint32_t& width, uint32_t& height);
        void EndWindow(GLFWwindow* window, WindowProbe* probe);
        void ReleaseWindow(GLFWwindow* window);   // before the window is destroyed

        // Timestamps (GL_TIMESTAMP)
        uint32_t WriteTimestamp();
        bool ReadTimestamp(uint32_t index, uint64_t serial, bool wait, uint64_t& ns);
        // Occlusion queries (GL_SAMPLES_PASSED): begin / end (in the same command list), the result from the read-back
        // buffer
        uint32_t BeginOcclusion();
        void EndOcclusion(uint32_t index);
        bool ReadOcclusion(uint32_t index, uint64_t serial, bool wait, uint64_t& samples);

        // HLSL -> bytecode (d3dcompiler_47)
        static bool CompileHLSL(const std::string& source, const char* name, const char* entry, const char* target, std::vector<uint8_t>& out, std::string& errors);

        void Barrier(ID3D12Resource* resource, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after, UINT subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES);

    private:
        struct RingChunk
        {
            ID3D12Resource* Resource = nullptr;
            uint8_t* Cpu = nullptr;
            D3D12_GPU_VIRTUAL_ADDRESS Gpu = 0;
            uint64_t Size = 0;
        };
        struct Frame
        {
            ID3D12CommandAllocator* Allocator = nullptr;
            uint64_t Serial = 0;                          // the last submit's signal
            std::vector<RingChunk> Chunks;                // the first chunk persistent, overflows released when the frame finishes
            size_t Chunk = 0;
            uint64_t Offset = 0;
            std::vector<IUnknown*> Garbage;
            uint32_t DescriptorCursor = 0;
        };

        static constexpr uint32_t kBackbuffers = 3;
        // A window's swap chain
        struct WindowTarget
        {
            GLFWwindow* Window = nullptr;
            HWND Hwnd = nullptr;
            IDXGISwapChain3* Swapchain = nullptr;
            ID3D12Resource* Backbuffers[kBackbuffers] = {};
            CpuDescriptor Views[kBackbuffers];
            uint32_t Width = 0, Height = 0;
            uint32_t Current = 0;
            bool Acquired = false;                    // the current back buffer is being drawn into
            // A further window has a queue of its own: Free is signalled while it has room for a picture, a frame without room is skipped. Without it all windows
            // share the device's queue, and one the main window's pictures fill (a busy graphics card) refuses the picture in nearly every frame
            HANDLE Free = nullptr;
            bool HasRoom = false;                     // room was taken, nothing presented yet
            UINT Flags = 0;                           // of the swap chain (ResizeBuffers wants the same)
        };
        bool CreateSwapchain(WindowTarget& t, std::string& error);
        void AcquireBackbuffers(WindowTarget& t);
        void ReleaseBackbuffers(WindowTarget& t);
        ID3D12Resource* BeginBackbuffer(WindowTarget& t, D3D12_CPU_DESCRIPTOR_HANDLE& rtv);
        void Destroy(WindowTarget& t);
        WindowTarget* FindWindow(GLFWwindow* window);
        void Submit();
        void WaitSerial(uint64_t serial);
        void BeginFrame(Frame& f);
        void OpenList(Frame& f);
        bool NewChunk(Frame& f, uint64_t size);

        GLFWwindow* m_Window = nullptr;
        HMODULE m_D3D12 = nullptr;
        ID3D12Device* m_Device = nullptr;
        ID3D12CommandQueue* m_Queue = nullptr;
        ID3D12GraphicsCommandList* m_List = nullptr;
        ID3D12Fence* m_Fence = nullptr;
        HANDLE m_FenceEvent = nullptr;
        uint64_t m_NextSerial = 1;
        uint64_t m_FrameSerial = 1;
        uint64_t m_ListEpoch = 1;
        bool m_ListOpen = false;
        Frame m_Frames[kFrames];
        uint32_t m_FrameIndex = 0;
        ID3D12RootSignature* m_RootSignature = nullptr;

        DescriptorPool m_Pools[D3D12_DESCRIPTOR_HEAP_TYPE_NUM_TYPES];
        ID3D12DescriptorHeap* m_ShaderHeap = nullptr;    // CBV/SRV/UAV, a section per frame
        ID3D12DescriptorHeap* m_SamplerHeap = nullptr;
        uint32_t m_ShaderHeapSize = 0, m_ShaderIncrement = 0, m_SamplerIncrement = 0, m_SamplerCursor = 0;
        std::unordered_map<uint64_t, D3D12_GPU_DESCRIPTOR_HANDLE> m_SamplerTables;

        IDXGIFactory4* m_Factory = nullptr;
        WindowTarget m_Main;
        std::vector<std::unique_ptr<WindowTarget>> m_Windows;   // the further windows (BeginWindow)
        std::vector<WindowTarget*> m_Shown;                     // drawn in the commands being recorded
        bool m_VSync = true;
        bool m_Tearing = false;

        ID3D12QueryHeap* m_QueryHeap = nullptr;
        ID3D12Resource* m_QueryReadback = nullptr;
        uint64_t* m_QueryData = nullptr;
        uint32_t m_QueryCursor = 0;
        uint64_t m_TimestampFrequency = 0;
        ID3D12QueryHeap* m_OcclusionHeap = nullptr;
        ID3D12Resource* m_OcclusionReadback = nullptr;
        uint64_t* m_OcclusionData = nullptr;
        uint32_t m_OcclusionCursor = 0;

        std::string m_DeviceName;
        uint32_t m_VendorId = 0;
        uint64_t m_VideoMemory = 0;
    };
}

#endif
