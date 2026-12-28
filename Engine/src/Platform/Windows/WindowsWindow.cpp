#include "WindowsWindow.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Core/Logging/Log.h"
#include "Core/Input/Input.h"
#include "Core/Events/ApplicationEvent.h"
#include "Core/Events/KeyEvent.h"
#include "Core/Events/MouseEvent.h"
#include "Renderer/Renderer.h"
#include "Core/ImGui/ImGuiLayer.h"
#include "Core/Base/NativeDialog.h"
#include "Core/Base/WindowsSplash.h"
#include "Core/Debug/StartupTrace.h"

#include <imgui.h>

#include <GLFW/glfw3.h>
#if defined(__EMSCRIPTEN__)
    #include <GLFW/emscripten_glfw3.h>
#endif
#include "stb_image.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include "Renderer/StbFlip.h"
#if defined(__APPLE__)
    #include <TargetConditionals.h>
    #if TARGET_OS_OSX
        #include <CoreFoundation/CoreFoundation.h>
    #endif
#endif

#ifdef CQ_PLATFORM_WINDOWS
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #define GLFW_EXPOSE_NATIVE_WIN32
    #include <GLFW/glfw3native.h>
#endif

namespace Conqueror
{
    static uint8_t s_GLFWWindowCount = 0;

    // 375: window events while the system file dialog is open (NativeDialog::Pump)
    namespace
    {
        struct NativeDialogState
        {
            bool Active = false;
            bool PendingResize = false;
            int Width = 0, Height = 0;
            bool PendingClose = false;
            uint64_t Pumps = 0;
            double Start = 0.0, Last = 0.0, MaxGap = 0.0;
        };
        NativeDialogState s_NativeDialog;
        NativeDialog::Stats s_NativeDialogLast;
    }

    NativeDialog::Stats NativeDialog::LastStats() { return s_NativeDialogLast; }

    int NativeDialog::Pump(void*)
    {
        auto& d = s_NativeDialog;
        const double now = glfwGetTime();
        if (!d.Active)
        {
            d = NativeDialogState{};
            d.Active = true;
            d.Start = d.Last = now;
        }
        d.MaxGap = std::max(d.MaxGap, now - d.Last);
        d.Last = now;
        ++d.Pumps;
#ifndef CQ_PLATFORM_MACOS
        glfwPollEvents();   // on a Mac the panel's own loop hands out the events; fetching them here would take them from it
#endif
        if (const char* t = std::getenv("CQ_NATIVE_DIALOG_TEST_CANCEL_MS"))
            if ((now - d.Start) * 1000.0 >= std::atof(t))
                return 1;
        return 0;
    }

    bool NativeDialog::Active() { return s_NativeDialog.Active; }

    static void GLFWErrorCallback(int error, const char* description)
    {
#if defined(GLFW_FEATURE_UNAVAILABLE)
        // This window system has no such thing (on Wayland a program does not place its windows): not an error of the game
        if (error == GLFW_FEATURE_UNAVAILABLE)
        {
            CQ_CORE_TRACE("GLFW: {0}", description ? description : "");
            return;
        }
#endif
        CQ_CORE_ERROR("GLFW Error ({0}): {1}", error, description);
        // The log is asynchronous: so the window creation errors show before a crash too
        std::fprintf(stderr, "GLFW Error (%d): %s\n", error, description ? description : "");
        std::fflush(stderr);
    }

    // The window / graphics context could not be created at all: exit with a clear message (instead of
    // a null pointer crash)
    [[noreturn]] static void FatalWindowError(const char* what)
    {
        CQ_CORE_CRITICAL("{0}", what);
        Log::FlushAll();
        std::fprintf(stderr, "Conqueror: %s\n", what);
#ifdef CQ_PLATFORM_WINDOWS
        if (!std::getenv("CQ_AUTOMATION"))   // nobody presses OK in an automated run: it would never end
            MessageBoxA(nullptr, what, "Conqueror's Engine", MB_OK | MB_ICONERROR);
#elif defined(CQ_PLATFORM_MACOS) && !defined(CQ_PLATFORM_IOS)
        // Started from the Finder nobody sees the text above: the program only seemed to do nothing. CoreFoundation's alert needs no window or event loop
        if (!std::getenv("CQ_AUTOMATION"))
        {
            CFStringRef text = CFStringCreateWithCString(nullptr, what, kCFStringEncodingUTF8);
            CFOptionFlags answer = 0;
            CFUserNotificationDisplayAlert(0.0, kCFUserNotificationStopAlertLevel, nullptr, nullptr, nullptr, CFSTR("Conqueror's Engine could not start"),
                                           text, CFSTR("OK"), nullptr, nullptr, &answer);
            if (text)
                CFRelease(text);
        }
#endif
        std::exit(1);
    }

    // The back ends to try, one after the other: the requested one, then the system's own, then every other one in this build. (A project set to
    // Vulkan did not open on a Windows computer without a Vulkan and an OpenGL driver: only OpenGL was tried after it, although Direct3D worked)
    static std::vector<RendererAPI::Backend> BackendsToTry(RendererAPI::Backend requested)
    {
        using Backend = RendererAPI::Backend;
        std::vector<Backend> order = { requested };
        if (const char* only = std::getenv("CQ_RENDERER_ONLY"); only && *only == '1')   // tests: no other one instead
            return order;
#if defined(CQ_PLATFORM_WINDOWS)
        const Backend others[] = { Backend::Direct3D11, Backend::OpenGL, Backend::Vulkan, Backend::Direct3D12 };
#elif defined(CQ_PLATFORM_MACOS)
        const Backend others[] = { Backend::Metal, Backend::Vulkan, Backend::OpenGL };
#else
        const Backend others[] = { Backend::OpenGL, Backend::Vulkan };
#endif
        for (Backend backend : others)
            if (backend != requested && RendererAPI::IsBackendCompiled(backend))
                order.push_back(backend);
        return order;
    }

    // Wayland app_id / X11 class: for the desktop integration (.desktop StartupWMClass) and for the AGL compositor to map
    // the window to the app. Changed with the CQ_APP_ID environment variable (the AGL service file sets it)
    static void ApplyIdentityHints()
    {
        const char* id = std::getenv("CQ_APP_ID");
        const char* appId = id && *id ? id : "conqueror";
        glfwWindowHintString(GLFW_WAYLAND_APP_ID, appId);
        glfwWindowHintString(GLFW_X11_CLASS_NAME, appId);
        glfwWindowHintString(GLFW_X11_INSTANCE_NAME, appId);
    }

    Window* Window::Create(const WindowProps& props)
    {
        return new WindowsWindow(props);
    }

    WindowsWindow::WindowsWindow(const WindowProps& props)
    {
        Init(props);
    }

    WindowsWindow::~WindowsWindow()
    {
        Shutdown();
    }

#if defined(__linux__) && !defined(CQ_PLATFORM_ANDROID) && !defined(CQ_PLATFORM_OHOS)
    // AMD cards up to Vega whose memory the CPU does not see as a whole (no Resizable BAR): radeonsi copies every new shader with the GPU, from a
    // context of its own, right after mapping the shader's memory. On an RX 580 the card sometimes still took a block mapped a moment before as
    // unmapped: the copy went nowhere, the shader's code was garbage and the GPU hung, together with the desktop (three times in three days of
    // automated tests, each time a write to the first pages of a new block; probably the kernel, which flushes the card's address cache after the
    // page entries but not after the directory entry of a new page table). With this option of the driver the CPU writes the shaders. Read once by
    // the driver when the first context is made, so it is set before that. CQ_GPU_SHADER_COPY=1 keeps the driver's own way
    static void WriteShadersWithTheCPU()
    {
        const char* keep = std::getenv("CQ_GPU_SHADER_COPY");
        const char* set = std::getenv("AMD_DEBUG");
        if ((keep && *keep == '1') || (set && std::strstr(set, "nodmashaders")))
            return;
        for (int card = 0; card < 16; ++card)
        {
            const std::string device = "/sys/class/drm/card" + std::to_string(card) + "/device/";
            unsigned long long vendor = 0, total = 0, visible = 0;
            auto read = [&](const char* name, unsigned long long& value, int base)
            {
                std::ifstream file(device + name);
                std::string text;
                if (file >> text)
                    value = std::strtoull(text.c_str(), nullptr, base);
                return value != 0;
            };
            std::error_code ec;
            if (!read("vendor", vendor, 16) || vendor != 0x1002 || !read("mem_info_vram_total", total, 10) || !read("mem_info_vis_vram_total", visible, 10)
                || visible >= total || std::filesystem::exists(device + "ip_discovery", ec))
                continue;
            setenv("AMD_DEBUG", (set && *set ? std::string(set) + ",nodmashaders" : std::string("nodmashaders")).c_str(), 1);
            CQ_CORE_INFO("AMD graphics card {0}: the CPU writes the shaders to its memory (AMD_DEBUG=nodmashaders)", card);
            return;
        }
    }
#endif

    void WindowsWindow::Init(const WindowProps& props)
    {
        m_Data.Title = props.Title;
        m_Data.Width = props.Width;
        m_Data.Height = props.Height;

        CQ_CORE_INFO("Creating window {0} ({1}, {2})", props.Title, props.Width, props.Height);

        if (s_GLFWWindowCount == 0)
        {
#if defined(GLFW_PLATFORM) && !defined(CQ_PLATFORM_WINDOWS) && !defined(CQ_PLATFORM_MACOS) && !defined(CQ_PLATFORM_ANDROID) && !defined(CQ_PLATFORM_QNX)
            // Linux / BSD: the window system preference (Project Settings > Player > Linux / FreeBSD or CQ_DISPLAY_SERVER)
            if (const char* ds = std::getenv("CQ_DISPLAY_SERVER"); ds && *ds)
            {
                std::string want = ds;
                std::transform(want.begin(), want.end(), want.begin(), [](unsigned char c) { return (char)std::tolower(c); });
                const int platform = want == "wayland" ? GLFW_PLATFORM_WAYLAND : want == "x11" ? GLFW_PLATFORM_X11 : 0;
                if (platform && glfwPlatformSupported(platform))
                {
                    glfwInitHint(GLFW_PLATFORM, platform);
                    CQ_CORE_INFO("Display server: {0} (CQ_DISPLAY_SERVER)", want);
                }
                else if (platform)
                    CQ_CORE_WARN("Display server {0} is not available in this build; using the default", want);
            }
#endif
#if defined(__linux__) && !defined(CQ_PLATFORM_ANDROID) && !defined(CQ_PLATFORM_OHOS)
            WriteShadersWithTheCPU();
#endif
#if defined(CQ_PLATFORM_MACOS) && !defined(CQ_PLATFORM_IOS)
            // In an app bundle GLFW would change the working folder to Contents/Resources: the programs set their own (the shaders were not found)
            glfwInitHint(GLFW_COCOA_CHDIR_RESOURCES, GLFW_FALSE);
#endif
            [[maybe_unused]] int success = glfwInit();
#if defined(GLFW_PLATFORM) && !defined(CQ_PLATFORM_WINDOWS) && !defined(CQ_PLATFORM_MACOS) && !defined(CQ_PLATFORM_ANDROID) && !defined(CQ_PLATFORM_QNX)
            // If the requested window system is not in this session (e.g. X11 requested, only Wayland present), retry
            // with the default
            if (!success)
            {
                CQ_CORE_WARN("Requested display server could not start; falling back to automatic selection");
                glfwInitHint(GLFW_PLATFORM, GLFW_ANY_PLATFORM);
                success = glfwInit();
            }
#endif
            CQ_CORE_ASSERT(success, "Could not initialize GLFW!");
            glfwSetErrorCallback(GLFWErrorCallback);
        }

        bool maximized = props.Maximized;
#if defined(CQ_PLATFORM_MACOS) && !defined(CQ_PLATFORM_IOS)
        // A test run gets the size it asks for, also when the screen is smaller (GLFWWindow constrainFrameRect in External/glfw)
        if (std::getenv("CQ_AUTOMATION"))
            maximized = false;
#endif
        // CQ_WINDOW_SIZE=<width>x<height> (tests): the main window has this size instead of the maximised one, which differs from system to system
        int width = (int)props.Width, height = (int)props.Height;
        if (const char* size = std::getenv("CQ_WINDOW_SIZE"); size && s_GLFWWindowCount == 0)
            if (int w = 0, h = 0; std::sscanf(size, "%dx%d", &w, &h) == 2 && w > 0 && h > 0)
            {
                width = w;
                height = h;
                maximized = false;
                // (not for the programs this one starts: a game keeps its own size)
#if defined(CQ_PLATFORM_WINDOWS)
                _putenv_s("CQ_WINDOW_SIZE", "");
#else
                unsetenv("CQ_WINDOW_SIZE");
#endif
            }
        auto createWindow = [&]() { return glfwCreateWindow(width, height, m_Data.Title.c_str(), nullptr, nullptr); };
        const std::vector<RendererAPI::Backend> backends = BackendsToTry(RendererAPI::GetBackend());
        for (size_t i = 0; i < backends.size() && !m_Window; ++i)
        {
            RendererAPI::SetBackend(backends[i]);
            glfwDefaultWindowHints();
            ApplyIdentityHints();
            glfwWindowHint(GLFW_MAXIMIZED, maximized ? GLFW_TRUE : GLFW_FALSE);
            glfwWindowHint(GLFW_VISIBLE, props.Visible ? GLFW_TRUE : GLFW_FALSE);
            if (backends[i] == RendererAPI::Backend::OpenGL)
            {
                // Debug context: always in a Debug build, with CQ_GL_DEBUG=1 in the others (to see the driver warnings)
                #if defined(CQ_DEBUG_BUILD)
                    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
                #else
                    if (const char* dbg = std::getenv("CQ_GL_DEBUG"); dbg && (dbg[0] == '1' || dbg[0] == '2'))
                        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
                #endif
                // The requested OpenGL profile (--gl=3.3 / 4.1 / es3.2 ...); default: the driver's
                // highest
                GLProfile::ApplyWindowHints();

                // MSAA (Multi-Sample Anti-Aliasing) - 4x samples
                glfwWindowHint(GLFW_SAMPLES, 4);
                m_Window = createWindow();
                if (!m_Window)
                {
                    // A multisampled default framebuffer may not be supported (virtual machine, remote desktop)
                    CQ_CORE_WARN("Window creation with 4x MSAA failed, retrying without multisampling");
                    glfwWindowHint(GLFW_SAMPLES, 0);
                    m_Window = createWindow();
                }
            }
            else
            {
                // The other back ends draw into a window without a GL context
                glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
                m_Window = createWindow();
            }
            m_Context = m_Window ? GraphicsContext::Create(m_Window) : nullptr;
            if (m_Context && m_Context->Init())
                break;
            if (i + 1 < backends.size())
                CQ_CORE_WARN("{0} backend unavailable, falling back to {1}", RendererAPI::GetBackendName(), RendererAPI::GetBackendName(backends[i + 1]));
            delete m_Context;
            m_Context = nullptr;
            if (m_Window)
                glfwDestroyWindow(m_Window);
            m_Window = nullptr;
        }
        if (!m_Window)
#if defined(__ANDROID__)
            FatalWindowError("Could not create the window / OpenGL ES context (OpenGL ES 3.0+ required).");
#elif defined(CQ_PLATFORM_MACOS)
            FatalWindowError("This Mac offers neither Metal, Vulkan nor OpenGL 4.1, the engine needs one of them. "
                             "In a virtual machine, turn on 3D graphics for it.");
#elif defined(CQ_PLATFORM_WINDOWS)
            FatalWindowError("This computer offers neither Direct3D 11, Direct3D 12, Vulkan nor OpenGL 4.1, the engine needs one of them. "
                             "Update the driver of your graphics card.");
#else
            FatalWindowError("Could not create the window: neither OpenGL 4.1 nor Vulkan works here. Update your graphics driver.");
#endif
        ++s_GLFWWindowCount;
        CQ_CORE_INFO("Graphics backend: {0}", m_Context->GetName());
        StartupTrace::Mark(std::string("window and graphics ready (") + m_Context->GetName() + ")");
        // The hints carry over to later windows: so panels dragged out of the main window (ImGui platform windows) do not open
        // maximised or hidden
        glfwWindowHint(GLFW_MAXIMIZED, GLFW_FALSE);
        glfwWindowHint(GLFW_VISIBLE, GLFW_TRUE);

        // The platform may not give the requested size (Android / QNX fullscreen, automotive system bars, a tiling
        // window manager): the UI and the view start from the real size
        {
            int actualWidth = 0, actualHeight = 0;
            glfwGetWindowSize(m_Window, &actualWidth, &actualHeight);
            if (actualWidth > 0 && actualHeight > 0 && ((uint32_t)actualWidth != m_Data.Width || (uint32_t)actualHeight != m_Data.Height))
            {
                CQ_CORE_INFO("Window size is {0}x{1} (requested {2}x{3})", actualWidth, actualHeight, m_Data.Width, m_Data.Height);
                m_Data.Width = (uint32_t)actualWidth;
                m_Data.Height = (uint32_t)actualHeight;
            }
        }

#if defined(__EMSCRIPTEN__)
        // Web: the canvas follows the size of its container on the page (#cq-container) and the screen's pixel density (the Default
        // / Full Window templates)
        emscripten_glfw_make_canvas_resizable(m_Window, "#cq-container", nullptr);
#endif
        glfwSetWindowUserPointer(m_Window, &m_Data);
        SetVSync(true);

        // Set GLFW callbacks
        glfwSetWindowSizeCallback(m_Window, [](GLFWwindow* window, int width, int height)
        {
            WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
            data.Width = width;
            data.Height = height;
            if (s_NativeDialog.Active)
            {
                // Applied when the dialog closes: so the targets are not rebuilt in the middle of a frame
                // (inside a menu item)
                s_NativeDialog.PendingResize = true;
                s_NativeDialog.Width = width;
                s_NativeDialog.Height = height;
                return;
            }

            WindowResizeEvent event(width, height);
            data.EventCallback(event);
        });

        glfwSetWindowCloseCallback(m_Window, [](GLFWwindow* window)
        {
            WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
            if (s_NativeDialog.Active)
            {
                s_NativeDialog.PendingClose = true;
                return;
            }
            WindowCloseEvent event;
            data.EventCallback(event);
        });

        glfwSetDropCallback(m_Window, [](GLFWwindow* window, int count, const char* paths[])
        {
            if (s_NativeDialog.Active)
                return;   // no drops into the editor while a modal dialog is open
            WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);
            WindowFileDropEvent event(std::vector<std::string>(paths, paths + count));
            data.EventCallback(event);
        });

        glfwSetKeyCallback(m_Window, [](GLFWwindow* window, int key, [[maybe_unused]] int scancode, int action, [[maybe_unused]] int mods)
        {
            if (s_NativeDialog.Active)
                return;   // no input into the editor while a modal dialog is open (so the shortcuts do not run inside the menu item)
            WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);

            switch (action)
            {
                case GLFW_PRESS:
                {
                    KeyPressedEvent event(static_cast<KeyCode>(key), 0);
                    data.EventCallback(event);
                    break;
                }
                case GLFW_RELEASE:
                {
                    KeyReleasedEvent event(static_cast<KeyCode>(key));
                    data.EventCallback(event);
                    break;
                }
                case GLFW_REPEAT:
                {
                    KeyPressedEvent event(static_cast<KeyCode>(key), 1);
                    data.EventCallback(event);
                    break;
                }
            }
        });

        glfwSetCharCallback(m_Window, [](GLFWwindow* window, unsigned int keycode)
        {
            if (s_NativeDialog.Active)
                return;
            WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);

            KeyTypedEvent event(static_cast<KeyCode>(keycode));
            data.EventCallback(event);
        });

        glfwSetMouseButtonCallback(m_Window, [](GLFWwindow* window, int button, int action, [[maybe_unused]] int mods)
        {
            if (s_NativeDialog.Active)
                return;
            WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);

            switch (action)
            {
                case GLFW_PRESS:
                {
                    MouseButtonPressedEvent event(static_cast<MouseCode>(button));
                    data.EventCallback(event);
                    break;
                }
                case GLFW_RELEASE:
                {
                    MouseButtonReleasedEvent event(static_cast<MouseCode>(button));
                    data.EventCallback(event);
                    break;
                }
            }
        });

        glfwSetScrollCallback(m_Window, [](GLFWwindow* window, double xOffset, double yOffset)
        {
            if (s_NativeDialog.Active)
                return;
            WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);

            // Accumulate so it can be read by polling too (independent of ImGui swallowing the
            // event)
            Input::AddMouseScrollDelta((float)yOffset);

            MouseScrolledEvent event((float)xOffset, (float)yOffset);
            data.EventCallback(event);
        });

        glfwSetCursorPosCallback(m_Window, [](GLFWwindow* window, double xPos, double yPos)
        {
            if (s_NativeDialog.Active)
                return;
            WindowData& data = *(WindowData*)glfwGetWindowUserPointer(window);

            MouseMovedEvent event((float)xPos, (float)yPos);
            data.EventCallback(event);
        });
    }

    void WindowsWindow::Shutdown()
    {
        // The Vulkan surface must be released before the window
        delete m_Context;
        m_Context = nullptr;
        glfwDestroyWindow(m_Window);
        --s_GLFWWindowCount;

        if (s_GLFWWindowCount == 0)
        {
            glfwTerminate();
        }
    }

    static bool s_ShowAfterPresent = false;   // set by Show(), applied in OnUpdate after the buffer swap

    void WindowsWindow::OnUpdate()
    {
        if (s_NativeDialog.Active)
        {
            // 375: the dialog closed, we are back in the main loop. The inputs that fell into ImGui's queue while the dialog was open are
            // dropped; the deferred resize / close request is applied now
            NativeDialogState d = s_NativeDialog;
            s_NativeDialog.Active = false;
            if (ImGui::GetCurrentContext())
                ImGui::GetIO().ClearEventsQueue();
            CQ_CORE_INFO("Native dialog closed after {0:.2f} s: window events processed {1} times, longest gap {2:.0f} ms",
                         d.Last - d.Start, d.Pumps, d.MaxGap * 1000.0);
            s_NativeDialogLast.Dialogs++;
            s_NativeDialogLast.Seconds = d.Last - d.Start;
            s_NativeDialogLast.Pumps = d.Pumps;
            s_NativeDialogLast.MaxGap = d.MaxGap;
            if (d.PendingResize)
            {
                WindowResizeEvent event(d.Width, d.Height);
                m_Data.EventCallback(event);
            }
            if (d.PendingClose)
            {
                WindowCloseEvent event;
                m_Data.EventCallback(event);
            }
        }
        glfwPollEvents();
#if defined(GLFW_PLATFORM_WAYLAND) && defined(__linux__) && !defined(__ANDROID__)
        // Wayland: GLFW calls the size callback only for sizes that come from the desktop. After glfwSetWindowSize (a game package opened at its own size,
        // borderless fullscreen) the engine went on drawing for the old size and the window showed the lower left part of that picture
        if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
        {
            int width = 0, height = 0;
            glfwGetWindowSize(m_Window, &width, &height);
            if (width > 0 && height > 0 && (width != (int)m_Data.Width || height != (int)m_Data.Height))
            {
                m_Data.Width = width;
                m_Data.Height = height;
                WindowResizeEvent event(width, height);
                m_Data.EventCallback(event);
            }
        }
#endif
        const bool presented = !ImGuiLayer::ConsumeSkipPresent();
        if (presented)
            m_Context->SwapBuffers();

        if (s_ShowAfterPresent && presented && m_Window)   // (never shown on a frame that was held back: it would be black)
        {
            s_ShowAfterPresent = false;
#if defined(CQ_PLATFORM_WINDOWS) && !defined(__EMSCRIPTEN__)
            // No fade-in animation of the window frame: it showed the desktop through a half transparent window for a moment while opening (the
            // window already has its first rendered frame). dwmapi is loaded at run time (no import).
            if (HWND hwnd = glfwGetWin32Window(m_Window))
                if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll"))
                {
                    using SetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
                    if (auto setAttr = reinterpret_cast<SetAttrFn>(reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute"))))
                    {
                        const BOOL disable = TRUE;
                        setAttr(hwnd, 3 /* DWMWA_TRANSITIONS_FORCEDISABLED */, &disable, sizeof(disable));
                    }
                    FreeLibrary(dwm);
                }
#endif
            glfwShowWindow(m_Window);
            CQ_CORE_INFO("Window shown");
#if defined(CQ_PLATFORM_WINDOWS) && !defined(__EMSCRIPTEN__)
            // The editor's first window comes to the front and takes the focus (glfwShowWindow shows without activating: the window could stay behind the
            // program that was in front, with the card already gone). Not in automated runs.
            if (!std::getenv("CQ_AUTOMATION"))
                glfwFocusWindow(m_Window);
            // The loading card closes right here, in the same step that shows the editor window (Liste 4: the card never stays next to the editor; closing it a frame
            // later left it beside the window for 100 ms on a slow laptop and for seconds under a software renderer). Nothing happens without a card.
            WindowsSplash::Close();
#endif
        }

        if (m_Data.SoftVSync)
        {
            // Frame limiting at the display refresh rate (a cumulative target: no drift)
            int refresh = 60;
            if (GLFWmonitor* monitor = glfwGetPrimaryMonitor())
                if (const GLFWvidmode* mode = glfwGetVideoMode(monitor); mode && mode->refreshRate > 0)
                    refresh = mode->refreshRate;
            const double interval = 1.0 / (double)std::clamp(refresh, 24, 360);
            const double now = glfwGetTime();
            if (m_Data.NextFrameTime <= 0.0 || now - m_Data.NextFrameTime > 0.25)
                m_Data.NextFrameTime = now;   // the first frame or a long pause: realign
            m_Data.NextFrameTime += interval;
            const double wait = m_Data.NextFrameTime - now;
            if (wait > 0.0)
                std::this_thread::sleep_for(std::chrono::duration<double>(wait));
        }
    }

    // Show() is applied after the next buffer swap: the window then appears with a rendered frame, not an empty (white) one
    void WindowsWindow::Show()
    {
        if (m_Window)
            s_ShowAfterPresent = true;
    }

    void WindowsWindow::Hide()
    {
        s_ShowAfterPresent = false;
        if (m_Window)
            glfwHideWindow(m_Window);
    }

    void WindowsWindow::SetTitle(const std::string& title)
    {
        m_Data.Title = title;
        glfwSetWindowTitle(m_Window, title.c_str());
    }

    void WindowsWindow::SetFullscreenMode(int mode)
    {
        mode = std::clamp(mode, 0, 2);
        if (mode == m_FullscreenMode)
            return;
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* vm = monitor ? glfwGetVideoMode(monitor) : nullptr;
        if (m_FullscreenMode == 0)
        {
            // Save the window position / size to come back to
            glfwGetWindowPos(m_Window, &m_WindowedX, &m_WindowedY);
            glfwGetWindowSize(m_Window, &m_WindowedW, &m_WindowedH);
        }
        if (mode == 0 || !monitor || !vm)
        {
            glfwSetWindowAttrib(m_Window, GLFW_DECORATED, GLFW_TRUE);
            glfwSetWindowMonitor(m_Window, nullptr, m_WindowedX, m_WindowedY, m_WindowedW, m_WindowedH, 0);
            m_FullscreenMode = 0;
            return;
        }
        if (mode == 1)
        {
            // A borderless fullscreen window: the desktop resolution, the mode does not change
            // (fast alt-tab)
            glfwSetWindowMonitor(m_Window, nullptr, 0, 0, vm->width, vm->height, 0);
            glfwSetWindowAttrib(m_Window, GLFW_DECORATED, GLFW_FALSE);
            int mx = 0, my = 0;
            glfwGetMonitorPos(monitor, &mx, &my);
            glfwSetWindowPos(m_Window, mx, my);
            glfwSetWindowSize(m_Window, vm->width, vm->height);
        }
        else
        {
            glfwSetWindowMonitor(m_Window, monitor, 0, 0, vm->width, vm->height, vm->refreshRate);
        }
        m_FullscreenMode = mode;
        SetVSync(m_Data.VSync);
    }

    void WindowsWindow::SetResizable(bool resizable)
    {
        glfwSetWindowAttrib(m_Window, GLFW_RESIZABLE, resizable ? GLFW_TRUE : GLFW_FALSE);
    }

    bool WindowsWindow::SetIcon(const std::string& pngPath)
    {
#if defined(GLFW_PLATFORM_WAYLAND)
        // Wayland does not support a window icon (the icon comes from the app ID + the .desktop file): so no error is
        // logged
        if (glfwGetPlatform() == GLFW_PLATFORM_WAYLAND)
            return false;
#endif
        int w = 0, h = 0, channels = 0;
        const StbFlipScope stbFlip(false);
        unsigned char* pixels = stbi_load(pngPath.c_str(), &w, &h, &channels, 4);
        if (!pixels)
            return false;
#ifndef CQ_PLATFORM_MACOS   // a Mac window has no icon (the app's bundle has it), GLFW reports an error
        GLFWimage image{ w, h, pixels };
        glfwSetWindowIcon(m_Window, 1, &image);   // Not supported on Wayland (silently ignored)
#endif
        stbi_image_free(pixels);
        return true;
    }

    void WindowsWindow::SetVSync(bool enabled)
    {
#if defined(GLFW_PLATFORM_WAYLAND)
        const bool wayland = glfwGetPlatform() == GLFW_PLATFORM_WAYLAND;
#else
        const bool wayland = false;
#endif
        // On Wayland an invisible window gets no frame callbacks; a vsync'd swap freezes the game
        if (RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL)
            m_Context->SetVSync(enabled && !wayland);
        else
            glfwSwapInterval(enabled && !wayland ? 1 : 0);
        m_Data.SoftVSync = enabled && wayland;
        m_Data.NextFrameTime = 0.0;
        m_Data.VSync = enabled;
    }
}
