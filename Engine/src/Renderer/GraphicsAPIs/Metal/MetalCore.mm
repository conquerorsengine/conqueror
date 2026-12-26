#ifdef CQ_METAL_ENABLED

#include "MetalCore.h"
#include "Core/Logging/Log.h"

#if defined(CQ_PLATFORM_IOS)
    // iOS / iPadOS: the game view's own CAMetalLayer (Platform/iOS/GLFWiOS.mm)
    #import <UIKit/UIKit.h>
    #include "Platform/iOS/iOSPlatform.h"
    #include <GLFW/glfw3.h>
#else
    #import <Cocoa/Cocoa.h>
    #define GLFW_EXPOSE_NATIVE_COCOA
    #include <GLFW/glfw3.h>
    #include <GLFW/glfw3native.h>
#endif

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <mach/mach_time.h>
#include <sstream>

namespace Conqueror::MTL
{
    namespace
    {
        constexpr uint64_t kChunkSize = 32ull * 1024 * 1024;

        // A command buffer the GPU did not finish (Metal's completion thread sets it): from then on the shaders are noted
        std::atomic<bool> s_GpuError{ false };
        std::atomic<int> s_ErrorsLogged{ 0 };

        int EnvInt(const char* name)
        {
            const char* e = std::getenv(name);
            return e ? std::atoi(e) : 0;
        }

        std::string Join(const std::vector<std::string>& names)
        {
            std::string s;
            for (const std::string& n : names)
                s += (s.empty() ? "" : ", ") + n;
            return s.empty() ? "not noted" : s;
        }

        // Which encoders of a stopped command buffer had not finished
        void LogEncoderStates(NSError* error)
        {
            if (@available(macOS 11.0, iOS 14.0, tvOS 14.0, *))
            {
                NSArray<id<MTLCommandBufferEncoderInfo>>* infos = error.userInfo[MTLCommandBufferEncoderInfoErrorKey];
                int index = 0;
                for (id<MTLCommandBufferEncoderInfo> info in infos)
                {
                    const MTLCommandEncoderErrorState state = [info errorState];
                    if (state != MTLCommandEncoderErrorStateCompleted)
                        CQ_CORE_ERROR("[Metal]   encoder {0} {1}: {2}", index, [info label] ? [[info label] UTF8String] : "(no label)",
                                      state == MTLCommandEncoderErrorStateFaulted ? "FAULTED" : state == MTLCommandEncoderErrorStateAffected ? "affected" :
                                      state == MTLCommandEncoderErrorStatePending ? "not started" : "state unknown");
                    ++index;
                }
            }
        }
    }

    Core& Core::Get()
    {
        static Core s;
        return s;
    }

    uint64_t Core::NowNs()
    {
        static mach_timebase_info_data_t tb{};
        if (tb.denom == 0)
            mach_timebase_info(&tb);
        return mach_absolute_time() * tb.numer / tb.denom;
    }

    uint32_t Core::FramebufferWidth() const
    {
        int w = 0, h = 0;
        glfwGetFramebufferSize(m_Window, &w, &h);
        return (uint32_t)std::max(w, 1);
    }

    uint32_t Core::FramebufferHeight() const
    {
        int w = 0, h = 0;
        glfwGetFramebufferSize(m_Window, &w, &h);
        return (uint32_t)std::max(h, 1);
    }

    bool Core::Init(GLFWwindow* window, std::string& error)
    {
        m_Window = window;
        m_Device = MTLCreateSystemDefaultDevice();
        if (!m_Device)
        {
            error = "No Metal device";
            return false;
        }
        m_DeviceName = [[m_Device name] UTF8String];
        m_VideoMemory = [m_Device recommendedMaxWorkingSetSize];
        m_Queue = [m_Device newCommandQueue];
        if (!m_Queue)
        {
            error = "Cannot create the Metal command queue";
            return false;
        }

#if defined(CQ_PLATFORM_IOS)
        m_Layer = (__bridge CAMetalLayer*)iOS::MetalLayer();
        if (!m_Layer)
        {
            error = "No Metal view";
            return false;
        }
        m_Layer.device = m_Device;
        m_Layer.pixelFormat = MTLPixelFormatBGRA8Unorm;   // the engine's output is already sRGB-encoded
        m_Layer.framebufferOnly = YES;
        m_Layer.maximumDrawableCount = 3;
        m_Layer.contentsScale = iOS::ContentScale();
        m_Layer.drawableSize = CGSizeMake(FramebufferWidth(), FramebufferHeight());
#else
        NSWindow* nsWindow = (NSWindow*)glfwGetCocoaWindow(window);
        if (!nsWindow)
        {
            error = "No Cocoa window";
            return false;
        }
        m_Layer = [CAMetalLayer layer];
        m_Layer.device = m_Device;
        m_Layer.pixelFormat = MTLPixelFormatBGRA8Unorm;   // the engine's output is already sRGB-encoded
        m_Layer.framebufferOnly = YES;
        m_Layer.maximumDrawableCount = 3;
        m_Layer.contentsScale = [nsWindow backingScaleFactor];
        m_Layer.drawableSize = CGSizeMake(FramebufferWidth(), FramebufferHeight());
        NSView* view = [nsWindow contentView];
        [view setWantsLayer:YES];
        [view setLayer:m_Layer];
#endif

        m_Times = EnvInt("CQ_METAL_TIMES") > 0;
        m_Split = (uint32_t)std::max(EnvInt("CQ_METAL_SPLIT"), 0);
        m_NotePrograms = m_Times;
        if (const char* skip = std::getenv("CQ_METAL_SKIP"))
        {
            std::stringstream names(skip);
            for (std::string name; std::getline(names, name, ',');)
                if (!name.empty())
                    m_Skipped.push_back(name);
        }
        if (m_Times || m_Split || !m_Skipped.empty())
            CQ_CORE_INFO("[Metal] Diagnostics: GPU times {0}, encoders per command buffer {1}, skipped shaders: {2}", m_Times ? "on" : "off",
                         m_Split ? std::to_string(m_Split) : "all", Join(m_Skipped));
        m_Inflight = dispatch_semaphore_create(kFrames);
        for (Frame& f : m_Frames)
            if (!NewChunk(f, kChunkSize))
            {
                error = "Cannot allocate the upload ring";
                return false;
            }
        CQ_CORE_INFO("[Metal] Device: {0} ({1} MB working set)", m_DeviceName, m_VideoMemory / (1024 * 1024));
        return true;
    }

    void Core::SetVSync(bool enabled)
    {
#if defined(CQ_PLATFORM_IOS)
        (void)enabled;   // on iOS presentation always follows the display refresh (CADisplayLink)
#else
        if (m_Layer)
            m_Layer.displaySyncEnabled = enabled ? YES : NO;
#endif
    }

    bool Core::NewChunk(Frame& f, uint64_t size)
    {
        id<MTLBuffer> b = [m_Device newBufferWithLength:std::max(size, kChunkSize) options:MTLResourceStorageModeShared | MTLResourceCPUCacheModeWriteCombined];
        if (!b)
            return false;
        f.Chunks.push_back(b);
        return true;
    }

    UploadAlloc Core::AllocUpload(uint64_t size, uint64_t alignment)
    {
        Frame& f = m_Frames[m_FrameIndex];
        alignment = std::max<uint64_t>(alignment, 16);
        size = std::max<uint64_t>(size, 1);
        for (;;)
        {
            id<MTLBuffer> c = f.Chunks[f.Chunk];
            const uint64_t at = (f.Offset + alignment - 1) / alignment * alignment;
            if (at + size <= [c length])
            {
                f.Offset = at + size;
                return { (uint8_t*)[c contents] + at, c, at };
            }
            if (f.Chunk + 1 < f.Chunks.size())
            {
                ++f.Chunk;
                f.Offset = 0;
                continue;
            }
            if (!NewChunk(f, size + alignment))
            {
                CQ_CORE_ERROR("[Metal] Upload ring allocation of {0} bytes failed", size);
                return {};
            }
            f.Chunk = f.Chunks.size() - 1;
            f.Offset = 0;
        }
    }

    bool Core::SupportsTextureAtomics() const
    {
        if (!m_Device)
            return false;
        if (@available(macOS 14.0, iOS 17.0, tvOS 17.0, *))
            return [m_Device supportsFamily:MTLGPUFamilyMetal3];
        return false;
    }

    id<MTLCommandBuffer> Core::CommandBuffer()
    {
        if (!m_Command && m_NotePrograms)
            if (@available(macOS 11.0, iOS 14.0, tvOS 14.0, *))
            {
                // Metal then tells for every encoder of a stopped command buffer whether it had finished, was running or had not started
                MTLCommandBufferDescriptor* d = [MTLCommandBufferDescriptor new];
                d.errorOptions = MTLCommandBufferErrorOptionEncoderExecutionStatus;
                m_Command = [m_Queue commandBufferWithDescriptor:d];
            }
        if (!m_Command)
            m_Command = [m_Queue commandBuffer];
        return m_Command;
    }

    void Core::NoteProgram(const std::string& label)
    {
        const std::string& name = label.empty() ? std::string("(unnamed)") : label;
        if (std::find(m_Programs.begin(), m_Programs.end(), name) == m_Programs.end())
            m_Programs.push_back(name);
        // The encoder's label (Xcode's frame capture, the encoder states of a stopped command buffer): its shaders
        id<MTLCommandEncoder> encoder = m_Render ? (id<MTLCommandEncoder>)m_Render : (id<MTLCommandEncoder>)m_Compute;
        if (!encoder || std::find(m_EncoderPrograms.begin(), m_EncoderPrograms.end(), name) != m_EncoderPrograms.end())
            return;
        m_EncoderPrograms.push_back(name);
        encoder.label = [NSString stringWithUTF8String:Join(m_EncoderPrograms).c_str()];
    }

    bool Core::Skips(const std::string& label) const
    {
        return !m_Skipped.empty() && std::find(m_Skipped.begin(), m_Skipped.end(), label) != m_Skipped.end();
    }

    // The error of a command buffer the GPU stopped (time limit, page fault ...) was written only to the system log, the game kept a black or
    // frozen picture without a word: it is reported with its GPU time and, from the second one on, the shaders in it
    void Core::Commit(void (^done)())
    {
        id<MTLCommandBuffer> cmd = CommandBuffer();
        const uint64_t frame = m_FrameSerial;
        const uint32_t encoders = m_Encoders;
        const bool times = m_Times;
        std::vector<std::string> programs;
        programs.swap(m_Programs);
        [cmd addCompletedHandler:^(id<MTLCommandBuffer> finished) {
            const double ms = ([finished GPUEndTime] - [finished GPUStartTime]) * 1000.0;
            if ([finished status] == MTLCommandBufferStatusError)
            {
                s_GpuError = true;
                if (s_ErrorsLogged.fetch_add(1) < 8)
                {
                    NSError* e = [finished error];
                    CQ_CORE_ERROR("[Metal] The GPU stopped a command buffer of frame {0} after {1:.0f} ms ({2} encoders): {3} (code {4}). Shaders: {5}", frame, ms, encoders,
                                  e ? [[e localizedDescription] UTF8String] : "unknown error", e ? (int)[e code] : 0, Join(programs));
                    LogEncoderStates(e);
                }
            }
            else if (times)
                CQ_CORE_INFO("[Metal] GPU frame {0}: {1:.2f} ms, {2} encoders: {3}", frame, ms, encoders, Join(programs));
            if (done)
                done();
        }];
        [cmd commit];
        m_Command = nil;
        m_Encoders = 0;
        if (s_GpuError)
            m_NotePrograms = true;
    }

    void Core::SplitCommands()
    {
        if (m_Split > 0 && m_Command && m_Encoders >= m_Split)
            Commit(nil);
        ++m_Encoders;
    }

    void Core::EndEncoding()
    {
        m_EncoderPrograms.clear();
        if (m_Render)
        {
            [m_Render endEncoding];
            m_Render = nil;
            ++m_EncoderEpoch;
        }
        if (m_Blit)
        {
            [m_Blit endEncoding];
            m_Blit = nil;
        }
        if (m_Compute)
        {
            [m_Compute endEncoding];
            m_Compute = nil;
        }
    }

    id<MTLRenderCommandEncoder> Core::BeginRender(MTLRenderPassDescriptor* pass)
    {
        EndEncoding();
        SplitCommands();
        m_Render = [CommandBuffer() renderCommandEncoderWithDescriptor:pass];
        return m_Render;
    }

    id<MTLBlitCommandEncoder> Core::Blit()
    {
        if (m_Blit)
            return m_Blit;
        EndEncoding();
        SplitCommands();
        m_Blit = [CommandBuffer() blitCommandEncoder];
        return m_Blit;
    }

    // Compute encoder (307): consecutive dispatches in the same encoder (serial dispatch: the next one sees what the
    // previous wrote)
    id<MTLComputeCommandEncoder> Core::Compute()
    {
        if (m_Compute)
            return m_Compute;
        EndEncoding();
        SplitCommands();
        m_Compute = [CommandBuffer() computeCommandEncoder];
        return m_Compute;
    }

    void Core::Flush()
    {
        if (!m_Device)
            return;
        EndEncoding();
        if (m_Command)
        {
            id<MTLCommandBuffer> cmd = m_Command;
            Commit(nil);
            [cmd waitUntilCompleted];
        }
    }

    id<CAMetalDrawable> Core::Drawable()
    {
        if (m_Drawable)
            return m_Drawable;
        const CGSize want = CGSizeMake(FramebufferWidth(), FramebufferHeight());
        if (m_Layer.drawableSize.width != want.width || m_Layer.drawableSize.height != want.height)
            m_Layer.drawableSize = want;
        m_Drawable = [m_Layer nextDrawable];
        return m_Drawable;
    }

    void Core::Present()
    {
        EndEncoding();
        id<MTLCommandBuffer> cmd = CommandBuffer();
        if (m_Drawable)
            [cmd presentDrawable:m_Drawable];
        const uint64_t serial = m_FrameSerial;
        dispatch_semaphore_t sem = m_Inflight;
        volatile uint64_t* completed = &m_CompletedFrame;
        Commit(^{
            if (*completed < serial)
                *completed = serial;
            dispatch_semaphore_signal(sem);
        });
        m_Drawable = nil;
        ++m_FrameSerial;
        m_FrameIndex = (m_FrameIndex + 1) % kFrames;
        // At most kFrames frames in flight: wait until the next ring slot's frame is done
        dispatch_semaphore_wait(m_Inflight, DISPATCH_TIME_FOREVER);
        Frame& f = m_Frames[m_FrameIndex];
        if (f.Chunks.size() > 1)
            f.Chunks.resize(1);
        f.Chunk = 0;
        f.Offset = 0;
    }

    void Core::Shutdown()
    {
        if (!m_Device)
            return;
        Flush();
        // Wait for the frames in flight to finish (so the semaphore count comes back)
        id<MTLCommandBuffer> fence = [m_Queue commandBuffer];
        [fence commit];
        [fence waitUntilCompleted];
        for (Frame& f : m_Frames)
            f.Chunks.clear();
        m_Drawable = nil;
#if !defined(CQ_PLATFORM_IOS)
        if (m_Layer)
        {
            NSWindow* nsWindow = (NSWindow*)glfwGetCocoaWindow(m_Window);
            if (nsWindow)
                [[nsWindow contentView] setLayer:nil];
        }
#endif
        m_Layer = nil;
        m_Queue = nil;
        m_Device = nil;
    }
}

#endif
