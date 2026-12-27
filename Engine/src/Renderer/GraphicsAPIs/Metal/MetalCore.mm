#ifdef CQ_METAL_ENABLED

#include "MetalCore.h"
#include "Core/Logging/Log.h"
#include "Renderer/RHI/GraphicsContext.h"
#include "Renderer/LostFrames.h"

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
        std::atomic<bool> s_FrameLost{ false };     // a command buffer was stopped since the last look (Recover)
        std::atomic<uint64_t> s_LostFrom{ UINT64_MAX };   // the first number of Once in a stopped one
        std::atomic<uint32_t> s_Queue{ 0 };         // the number of the queue in use
        std::atomic<bool> s_QueueIgnored{ false };  // Metal ignores everything it still sends
        constexpr NSInteger kAccessRevoked = 4;     // MTLCommandBufferErrorAccessRevoked, called Blacklisted in older SDKs
        constexpr double kNewQueueSeconds = 60.0;   // a new queue that has not answered then never will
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
        m_StopAtFrame = (uint64_t)std::max(EnvInt("CQ_METAL_STOP"), 0);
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
        // One less than the pieces of the ring: the frame that is being made has a piece too. With kFrames here the fourth frame wrote its data over that of
        // the first while the GPU still read it, whenever the GPU was three frames behind
        NewInflight(kFrames - 1);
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
        if (m_Gone)
        {
            m_Command = nil;
            m_Encoders = 0;
            m_Programs.clear();
            if (done)
                done();
            return;
        }
        id<MTLCommandBuffer> cmd = CommandBuffer();
        const uint64_t frame = m_FrameSerial;
        const uint32_t encoders = m_Encoders;
        const uint32_t queue = s_Queue;
        const uint64_t kept = m_KeptCommitted;
        m_KeptCommitted = m_KeptWork;
        const bool times = m_Times;
        std::vector<std::string> programs;
        programs.swap(m_Programs);
        [cmd addCompletedHandler:^(id<MTLCommandBuffer> finished) {
            const double ms = ([finished GPUEndTime] - [finished GPUStartTime]) * 1000.0;
            if ([finished status] == MTLCommandBufferStatusError)
            {
                NSError* e = [finished error];
                s_GpuError = true;
                if (queue == s_Queue)   // a late one of the queue before is counted already (Recover)
                {
                    uint64_t from = s_LostFrom;
                    while (kept < from && !s_LostFrom.compare_exchange_weak(from, kept)) {}
                    s_FrameLost = true;
                    if (e && [e code] == kAccessRevoked)
                        s_QueueIgnored = true;
                }
                if (s_ErrorsLogged.fetch_add(1) < 8)
                {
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

    void Core::Once(void (^work)())
    {
        work();
        void (^again)() = [work copy];
        m_Frames[m_FrameIndex].Kept.emplace_back(m_KeptWork++, again);   // after the work: it may have started a new command buffer
    }

    void Core::Flush()
    {
        if (!m_Device)
            return;
        EndEncoding();
        if (m_Command)
        {
            CommitAndWait();
        }
    }

    // TRIAL
    static int ZzMode() { static const int m = std::getenv("ZZ_WIN_MODE") ? atoi(std::getenv("ZZ_WIN_MODE")) : 1; return m; }
    static std::atomic<int> z_Begin{0}, z_NoPic{0}, z_Taken{0}, z_Handler{0}, z_Shown{0}, z_Done{0}, z_Nil{0}, z_WaitUs{0}, z_MainHandler{0}, z_MainShown{0}, z_MainFrames{0}, z_MainNil{0}, z_MainWaitUs{0};
    static std::shared_ptr<std::atomic<int>> z_Pending = std::make_shared<std::atomic<int>>(0);
    static void ZzMax(std::atomic<int>& a, uint64_t ns) { const int us = (int)(ns / 1000); int old = a; while (us > old && !a.compare_exchange_weak(old, us)) {} }

    id<CAMetalDrawable> Core::Drawable()
    {
        if (m_Drawable || m_Gone)   // gone: the pictures under way never come back, nextDrawable would wait a second for one in every frame
            return m_Drawable;
        const CGSize want = CGSizeMake(FramebufferWidth(), FramebufferHeight());
        if (m_Layer.drawableSize.width != want.width || m_Layer.drawableSize.height != want.height)
            m_Layer.drawableSize = want;
        const uint64_t z0 = NowNs();
        m_Drawable = [m_Layer nextDrawable];
        ZzMax(z_MainWaitUs, NowNs() - z0);
        if (!m_Drawable) ++z_MainNil;
        return m_Drawable;
    }

    void Core::AskPicture(const WindowTarget& t)
    {
        std::shared_ptr<NextPicture> next = t.Next;
        CAMetalLayer* layer = t.Layer;
        {
            std::lock_guard<std::mutex> lock(next->Lock);
            next->Asked = true;
        }
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0), ^{
            @autoreleasepool
            {
                const uint64_t z0 = NowNs();
                id<CAMetalDrawable> drawable = [layer nextDrawable];
                ZzMax(z_WaitUs, NowNs() - z0);
                if (!drawable) ++z_Nil;
                std::lock_guard<std::mutex> lock(next->Lock);
                next->Ready = drawable;
                next->Asked = false;
            }
        });
    }

    id<CAMetalDrawable> Core::BeginWindow(GLFWwindow* window)
    {
#if defined(CQ_PLATFORM_IOS)
        (void)window;   // a single window
        return nil;
#else
        if (m_Gone)
            return nil;
        auto it = std::find_if(m_Windows.begin(), m_Windows.end(), [window](const WindowTarget& w) { return w.Window == window; });
        if (it == m_Windows.end())
        {
            NSWindow* nsWindow = (NSWindow*)glfwGetCocoaWindow(window);
            if (!nsWindow)
                return nil;
            WindowTarget t;
            t.Window = window;
            t.Layer = [CAMetalLayer layer];
            t.Layer.device = m_Device;
            t.Layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
            t.Layer.framebufferOnly = NO;             // the test reads the picture
            t.Layer.maximumDrawableCount = 3;
            t.Layer.displaySyncEnabled = NO;
            t.Layer.contentsScale = [nsWindow backingScaleFactor];
            t.Next = std::make_shared<NextPicture>();
            if (ZzMode() == 2)
            {
                [[nsWindow contentView] setLayer:t.Layer];
                [[nsWindow contentView] setWantsLayer:YES];
            }
            else
            {
                [[nsWindow contentView] setWantsLayer:YES];
                [[nsWindow contentView] setLayer:t.Layer];
            }
            it = m_Windows.insert(m_Windows.end(), t);
        }
        WindowTarget& t = *it;
        ++z_Begin;
        if (ZzMode() == 0)
        {
            if (t.Drawable || z_Pending->load() >= 2) { ++z_NoPic; return nil; }
            int zw = 0, zh = 0;
            glfwGetFramebufferSize(window, &zw, &zh);
            if (t.Layer.drawableSize.width != zw || t.Layer.drawableSize.height != zh)
                t.Layer.drawableSize = CGSizeMake(std::max(zw, 1), std::max(zh, 1));
            const uint64_t z0 = NowNs();
            t.Drawable = [t.Layer nextDrawable];
            ZzMax(z_WaitUs, NowNs() - z0);
            if (t.Drawable) ++z_Taken; else ++z_Nil;
            return t.Drawable;
        }
        {
            std::lock_guard<std::mutex> lock(t.Next->Lock);
            if (t.Next->Asked)
            {
                ++z_NoPic;
                return nil;
            }
            t.Drawable = t.Next->Ready;
            t.Next->Ready = nil;
        }
        int w = 0, h = 0;
        glfwGetFramebufferSize(window, &w, &h);
        const NSUInteger width = (NSUInteger)std::max(w, 1), height = (NSUInteger)std::max(h, 1);
        if (t.Drawable && (t.Drawable.texture.width != width || t.Drawable.texture.height != height))
            t.Drawable = nil;   // of the size before
        if (!t.Drawable)
        {
            if (t.Layer.drawableSize.width != width || t.Layer.drawableSize.height != height)
                t.Layer.drawableSize = CGSizeMake(width, height);
            AskPicture(t);
            ++z_NoPic;
        }
        else
            ++z_Taken;
        return t.Drawable;
#endif
    }

    void Core::EndWindow(GLFWwindow* window, WindowProbe* probe)
    {
        auto it = std::find_if(m_Windows.begin(), m_Windows.end(), [window](const WindowTarget& w) { return w.Window == window; });
        if (it == m_Windows.end() || !it->Drawable)
            return;
        id<CAMetalDrawable> drawable = it->Drawable;
        it->Drawable = nil;
        const uint32_t width = (uint32_t)drawable.texture.width, height = (uint32_t)drawable.texture.height;
        id<MTLBuffer> copy = nil;
        if (probe)
        {
            copy = [m_Device newBufferWithLength:(NSUInteger)width * height * 4 options:MTLResourceStorageModeShared];
            [Blit() copyFromTexture:drawable.texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0) sourceSize:MTLSizeMake(width, height, 1)
                           toBuffer:copy destinationOffset:0 destinationBytesPerRow:(NSUInteger)width * 4 destinationBytesPerImage:(NSUInteger)width * height * 4];
        }
        EndEncoding();
        z_Pending->fetch_add(1);
        id<MTLCommandBuffer> zcmd = CommandBuffer();
        [drawable addPresentedHandler:^(id<MTLDrawable> d) { ++z_Handler; if (d.presentedTime > 0.0) ++z_Shown; z_Pending->fetch_sub(1); }];
        [zcmd addCompletedHandler:^(id<MTLCommandBuffer>) { ++z_Done; }];
        [zcmd presentDrawable:drawable];
        if (ZzMode() != 0)
            AskPicture(*it);
        if (copy)
        {
            Flush();
            probe->Measure((const uint8_t*)[copy contents], width, height, (size_t)width * 4, false, true);
        }
    }

    void Core::ReleaseWindow(GLFWwindow* window)
    {
        auto it = std::find_if(m_Windows.begin(), m_Windows.end(), [window](const WindowTarget& w) { return w.Window == window; });
        if (it == m_Windows.end())
            return;
        Flush();
        m_Windows.erase(it);
#if !defined(CQ_PLATFORM_IOS)
        if (NSWindow* nsWindow = (NSWindow*)glfwGetCocoaWindow(window))
            [[nsWindow contentView] setLayer:nil];
#endif
    }

    void Core::Present()
    {
        EndEncoding();
        id<MTLCommandBuffer> cmd = CommandBuffer();
        if (m_Drawable)
        {
            [m_Drawable addPresentedHandler:^(id<MTLDrawable> d) { ++z_MainHandler; if (d.presentedTime > 0.0) ++z_MainShown; }];
            [cmd presentDrawable:m_Drawable];
        }
        ++z_MainFrames;
        {
            static uint64_t zLast = NowNs();
            if (NowNs() - zLast > 1000000000ull && !m_Windows.empty())
            {
                const double sec = (double)(NowNs() - zLast) / 1e9;
                zLast = NowNs();
                NSWindow* w2 = (NSWindow*)glfwGetCocoaWindow(m_Windows[0].Window);
                NSWindow* w1 = nil;
                for (NSWindow* w in [NSApp windows]) if (w != w2 && [w isVisible]) { w1 = w; break; }
                CQ_CORE_INFO("[ZZWIN] mode {0} {1:.2f}s | win begin {2} nopic {3} taken {4} handler {5} shown {6} done {7} nil {8} wait {9} ms seen {10} visible {11} hz-sync {12} | main frames {13} handler {14} shown {15} nil {16} wait {17} ms seen {18} sync {19}",
                             ZzMode(), sec, z_Begin.exchange(0), z_NoPic.exchange(0), z_Taken.exchange(0), z_Handler.exchange(0), z_Shown.exchange(0), z_Done.exchange(0), z_Nil.exchange(0),
                             z_WaitUs.exchange(0) / 1000.0, ([w2 occlusionState] & NSWindowOcclusionStateVisible) ? 1 : 0, [w2 isVisible] ? 1 : 0, m_Windows[0].Layer.displaySyncEnabled ? 1 : 0,
                             z_MainFrames.exchange(0), z_MainHandler.exchange(0), z_MainShown.exchange(0), z_MainNil.exchange(0), z_MainWaitUs.exchange(0) / 1000.0,
                             w1 && ([w1 occlusionState] & NSWindowOcclusionStateVisible) ? 1 : 0, m_Layer.displaySyncEnabled ? 1 : 0);
            }
        }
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
        // Wait until the frame that used the next piece of the ring is done
        Await(m_Inflight);
        Recover();
        Frame& f = m_Frames[m_FrameIndex];
        if (f.Chunks.size() > 1)
            f.Chunks.resize(1);
        f.Chunk = 0;
        f.Offset = 0;
        f.Kept.clear();
    }

    // Not forever: a queue the system ignores never finishes anything
    bool Core::Await(dispatch_semaphore_t semaphore, double seconds)
    {
        const uint64_t start = NowNs();
        while (dispatch_semaphore_wait(semaphore, dispatch_time(DISPATCH_TIME_NOW, 100 * (int64_t)NSEC_PER_MSEC)) != 0)
            if (s_QueueIgnored || (seconds > 0.0 && (double)(NowNs() - start) > seconds * 1e9))
                return false;
        return true;
    }

    // The current command buffer to its end; false: it never came there
    bool Core::CommitAndWait(double seconds)
    {
        dispatch_semaphore_t done = dispatch_semaphore_create(0);
        Commit(^{ dispatch_semaphore_signal(done); });
        return Await(done, seconds);
    }

    // The frames that may be on their way beside the one being made. Counted up from zero: a semaphore that is released below the value it was made with stops the program
    void Core::NewInflight(uint32_t frames)
    {
        m_Inflight = dispatch_semaphore_create(0);
        for (uint32_t i = 0; i < frames; ++i)
            dispatch_semaphore_signal(m_Inflight);
    }

    // The system stopped a command buffer: a time limit, a fault, or another program's work on the same graphics card. After the second one it ignores the
    // command queue ("access revoked"): one more buffer comes back with an error, the following ones never, and the game waited for them for good behind a
    // black or frozen picture (Liste 6 item 8: the AR template in the iOS Simulator on a busy Mac). So every stop starts a new queue. What the stopped
    // frames should have brought over is sent again; the pictures that are drawn once or carried from frame to frame start again (LostFrames).
    // Shorter command buffers are no cure: a stop then hits several of them at once, which counts as several stops, and the access is revoked (simulator,
    // 8 encoders in each: 3 of 3 starts lost; the whole frame in one: 13 of 14 came back)
    // Once the access is revoked a new queue does not answer either (measured in the simulator): the program then goes on without a picture instead of
    // waiting for good, so that work can still be saved
    void Core::Recover()
    {
        if (m_StopAtFrame && m_FrameSerial == m_StopAtFrame)
            StopGpu();
        if (!s_FrameLost)
            return;
        // The frames on their way end first (or never will): all losses are known then, and the memory their data came from is still untouched
        for (uint32_t i = 1; i < kFrames && Await(m_Inflight); ++i) {}
        NewInflight(kFrames - 1);   // this frame has the other one
        m_CompletedFrame = m_FrameSerial - 1;
        for (int attempt = 0; attempt < 3 && s_FrameLost.exchange(false); ++attempt)
        {
            LostFrames::Note();
            if (id<MTLCommandQueue> queue = [m_Device newCommandQueue])
                m_Queue = queue;
            ++s_Queue;
            s_QueueIgnored = false;
            std::vector<std::pair<uint64_t, void (^)()>> again;
            for (const Frame& f : m_Frames)
                for (const auto& k : f.Kept)
                    if (k.first >= s_LostFrom)
                        again.push_back(k);
            std::sort(again.begin(), again.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            for (const auto& k : again)
                k.second();
            EndEncoding();
            // Also without copies: whether the new queue works
            if (!CommitAndWait(kNewQueueSeconds) && !s_QueueIgnored)
            {
                m_Gone = true;
                CQ_CORE_ERROR("[Metal] The system does not let this program use the graphics card any more (frame {0}): the picture stays as it is until the program is started again",
                              m_FrameSerial);
                break;
            }
            if (m_RecoversLogged < 8)
            {
                ++m_RecoversLogged;
                CQ_CORE_WARN("[Metal] New command queue after the stopped frames (frame {0}, {1}), {2} copies sent again", m_FrameSerial, s_FrameLost ? "it was stopped too" : "it works",
                             again.size());
            }
        }
        s_LostFrom = UINT64_MAX;
    }

    // CQ_METAL_STOP=<frame> (tests): a command buffer of about 40 seconds; the system stops it after 20 (measured in the iOS Simulator). Not work without an
    // end: nobody stops that there, the graphics card of the Mac hangs. CQ_METAL_STOPS=2: twice, after which the system revokes the access
    void Core::StopGpu()
    {
        NSError* error = nil;
        id<MTLLibrary> library = [m_Device newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal;\n"
                                                                 "kernel void busy(device atomic_uint* v [[buffer(0)]], constant uint& n [[buffer(1)]], uint i [[thread_position_in_grid]]) "
                                                                 "{ uint x = i + 1; for (uint k = 0; k < n; ++k) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; "
                                                                 "if ((k & 1023u) == 0u) atomic_fetch_add_explicit(v, x & 1u, memory_order_relaxed); } "
                                                                 "atomic_store_explicit(v + 1, x, memory_order_relaxed); }"
                                                        options:nil
                                                          error:&error];
        id<MTLComputePipelineState> pipeline = library ? [m_Device newComputePipelineStateWithFunction:[library newFunctionWithName:@"busy"] error:&error] : nil;
        id<MTLBuffer> values = [m_Device newBufferWithLength:64 options:MTLResourceStorageModeShared];
        if (!pipeline || !values)
        {
            CQ_CORE_ERROR("[Metal] CQ_METAL_STOP: {0}", error ? [[error localizedDescription] UTF8String] : "no pipeline");
            return;
        }
        const int stops = std::max(EnvInt("CQ_METAL_STOPS"), 1);
        CQ_CORE_INFO("[Metal] CQ_METAL_STOP: 40 seconds of work, {0} time(s), in frame {1}", stops, m_FrameSerial);
        const uint32_t rounds = 1u << 29;
        for (int i = 0; i < stops; ++i)
        {
            id<MTLComputeCommandEncoder> compute = Compute();
            [compute setComputePipelineState:pipeline];
            [compute setBuffer:values offset:0 atIndex:0];
            [compute setBytes:&rounds length:sizeof(rounds) atIndex:1];
            [compute dispatchThreadgroups:MTLSizeMake(128, 1, 1) threadsPerThreadgroup:MTLSizeMake(32, 1, 1)];
            EndEncoding();
            Commit(nil);
        }
    }

    void Core::Shutdown()
    {
        if (!m_Device)
            return;
        Flush();
        // Wait for the frames in flight to finish (so the semaphore count comes back)
        CommandBuffer();
        CommitAndWait();
        for (Frame& f : m_Frames)
            f.Chunks.clear();
        m_Drawable = nil;
        m_Windows.clear();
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
