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
#include <mach/mach_time.h>

namespace Conqueror::MTL
{
    namespace
    {
        constexpr uint64_t kChunkSize = 32ull * 1024 * 1024;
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
        if (!m_Command)
            m_Command = [m_Queue commandBuffer];
        return m_Command;
    }

    void Core::EndEncoding()
    {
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
        m_Render = [CommandBuffer() renderCommandEncoderWithDescriptor:pass];
        return m_Render;
    }

    id<MTLBlitCommandEncoder> Core::Blit()
    {
        if (m_Blit)
            return m_Blit;
        EndEncoding();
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
            [m_Command commit];
            [m_Command waitUntilCompleted];
            m_Command = nil;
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
        [cmd addCompletedHandler:^(id<MTLCommandBuffer>) {
            if (*completed < serial)
                *completed = serial;
            dispatch_semaphore_signal(sem);
        }];
        [cmd commit];
        m_Command = nil;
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
