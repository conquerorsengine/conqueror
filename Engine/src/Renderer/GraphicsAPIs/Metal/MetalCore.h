#pragma once

#ifdef CQ_METAL_ENABLED

// Included only from Objective-C++ (.mm, ARC) files.

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

struct GLFWwindow;

namespace Conqueror
{
    struct WindowProbe;
}

namespace Conqueror::MTL
{
    // Buffer indices: vertex attributes 0..15, constant buffers (register b) 16 + b
    constexpr uint32_t kConstantBufferBase = 16;
    constexpr uint32_t kMaxConstantBuffers = 12;
    constexpr uint32_t kMaxTextures = 31;
    constexpr uint32_t kMaxSamplers = 16;
    // The size table of the storage blocks (SPIRV-Cross spvBufferSizeConstants: for arrays with .length()), after the constant buffers
    // (307)
    constexpr uint32_t kBufferSizeIndex = kConstantBufferBase + kMaxConstantBuffers;
    constexpr uint32_t kFrames = 3;

    struct UploadAlloc
    {
        uint8_t* Cpu = nullptr;
        id<MTLBuffer> Buffer = nil;
        uint64_t Offset = 0;
    };

    // Metal device, command queue, frame ring (upload buffers), CAMetalLayer and encoder management. A
    // single encoder is open at a time: draws in the render encoder, copies in the blit encoder.
    class Core
    {
    public:
        static Core& Get();

        bool Init(GLFWwindow* window, std::string& error);
        void Shutdown();
        bool IsInitialized() const { return m_Device != nil; }

        id<MTLDevice> Device() const { return m_Device; }
        const std::string& DeviceName() const { return m_DeviceName; }
        uint64_t VideoMemory() const { return m_VideoMemory; }
        // Texture atomics (Metal 3.1, Apple7+ / Mac2): the image atomics (CMAA 2, FSR 2) work correctly only with these (307)
        bool SupportsTextureAtomics() const;
        uint32_t FramebufferWidth() const;
        uint32_t FramebufferHeight() const;
        void SetVSync(bool enabled);

        id<MTLCommandBuffer> CommandBuffer();
        // Render encoder (MtlGL opens it); closed when another encoder is wanted
        id<MTLRenderCommandEncoder> RenderEncoder() const { return m_Render; }
        id<MTLRenderCommandEncoder> BeginRender(MTLRenderPassDescriptor* pass);
        id<MTLBlitCommandEncoder> Blit();
        id<MTLComputeCommandEncoder> Compute();      // compute encoder (307)
        void EndEncoding();
        // Increments every time the render encoder closes (MtlGL rebuilds its bound state and
        // targets)
        uint64_t EncoderEpoch() const { return m_EncoderEpoch; }

        // Diagnostics (CQ_METAL_TIMES=1, always on after a GPU error): the shaders used in a command buffer, so that a failed one can be named
        bool NotesPrograms() const { return m_NotePrograms; }
        void NoteProgram(const std::string& label);
        // CQ_METAL_SKIP=Particle,Ribbon: the draws and dispatches of these shaders are left out (to find the one that breaks a frame)
        bool Skips(const std::string& label) const;

        // Work whose result is kept: data for a texture or a buffer, mipmaps, a ray tracing structure. Encoded now, and again (in the same order) when the
        // system stopped the command buffer it was in, see Recover. The block takes the encoder from Core itself
        void Once(void (^work)());

        // Submit the commands and wait for the GPU (read-back)
        void Flush();
        uint64_t FrameSerial() const { return m_FrameSerial; }
        uint64_t CompletedFrame() const { return m_CompletedFrame; }

        UploadAlloc AllocUpload(uint64_t size, uint64_t alignment);

        // Present: the current drawable (nil if none) and the end of the frame
        id<CAMetalDrawable> Drawable();
        void Present();
        // A further window of the program: its drawable to draw into, shown when the commands are done. Its display is never waited for: nil while the
        // layer has no free picture
        id<CAMetalDrawable> BeginWindow(GLFWwindow* window);
        void EndWindow(GLFWwindow* window, WindowProbe* probe);
        void ReleaseWindow(GLFWwindow* window);   // before the window is destroyed

        static uint64_t NowNs();

    private:
        struct Frame
        {
            std::vector<id<MTLBuffer>> Chunks;           // the first piece persistent, the overflows released when the frame ends
            size_t Chunk = 0;
            uint64_t Offset = 0;
            std::vector<std::pair<uint64_t, void (^)()>> Kept;   // Once: number and work; the data it reads is in the pieces above
        };
        // The next picture of a further window's layer. nextDrawable waits up to a second while the display holds all of them: it is asked
        // for on a thread of its own, the frame never waits for it. (Counting the pictures under way with addPresentedHandler does not work: with a second
        // window macOS calls the handlers seconds late, the window showed 0 to 2 pictures a second)
        struct NextPicture
        {
            std::mutex Lock;
            id<CAMetalDrawable> Ready = nil;
            bool Asked = false;
        };
        struct WindowTarget
        {
            GLFWwindow* Window = nullptr;
            CAMetalLayer* Layer = nil;
            id<CAMetalDrawable> Drawable = nil;
            std::shared_ptr<NextPicture> Next;
        };
        static void AskPicture(const WindowTarget& t);
        bool NewChunk(Frame& f, uint64_t size);
        // Commit the current command buffer; done runs on Metal's thread when the GPU has finished it
        void Commit(void (^done)());
        // CQ_METAL_SPLIT=N: a new command buffer after every N encoders
        void SplitCommands();
        bool Await(dispatch_semaphore_t semaphore, double seconds = 0.0);   // seconds: give up after them (0: no limit)
        bool CommitAndWait(double seconds = 0.0);
        void NewInflight(uint32_t frames);
        void Recover();
        void StopGpu();

        GLFWwindow* m_Window = nullptr;
        id<MTLDevice> m_Device = nil;
        id<MTLCommandQueue> m_Queue = nil;
        CAMetalLayer* m_Layer = nil;
        id<MTLCommandBuffer> m_Command = nil;
        id<MTLRenderCommandEncoder> m_Render = nil;
        id<MTLBlitCommandEncoder> m_Blit = nil;
        id<MTLComputeCommandEncoder> m_Compute = nil;
        id<CAMetalDrawable> m_Drawable = nil;
        std::vector<WindowTarget> m_Windows;             // the further windows (BeginWindow)
        dispatch_semaphore_t m_Inflight = nullptr;
        Frame m_Frames[kFrames];
        uint32_t m_FrameIndex = 0;
        uint64_t m_FrameSerial = 1;
        volatile uint64_t m_CompletedFrame = 0;
        uint64_t m_EncoderEpoch = 1;
        uint32_t m_Encoders = 0, m_Split = 0;            // encoders in the current command buffer, the most in one (0: no limit)
        uint64_t m_KeptWork = 0, m_KeptCommitted = 0;    // the numbers of Once: given out, committed
        uint64_t m_StopAtFrame = 0;                      // CQ_METAL_STOP
        uint32_t m_RecoversLogged = 0;
        bool m_Gone = false;                             // the system took the graphics card away for good: nothing is sent any more
        bool m_Times = false;
        bool m_NotePrograms = false;
        std::vector<std::string> m_Programs;             // of the current command buffer
        std::vector<std::string> m_Skipped;              // CQ_METAL_SKIP
        std::vector<std::string> m_EncoderPrograms;      // of the open encoder (its label, NoteProgram)
        std::string m_DeviceName;
        uint64_t m_VideoMemory = 0;
    };
}

#endif
