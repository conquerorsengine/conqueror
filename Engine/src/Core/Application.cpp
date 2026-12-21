#include <clocale>
#include <cctype>
#include "Core/Project/ProjectSettings.h"
#include "Core/Profiling/FrameProfiler.h"
#include "Networking/Multiplayer/NetworkSession.h"
#include "Timeline/TimelineSystem.h"
#include "Core/Serialization/PrefabSerializer.h"
#include "Scene/LevelStreaming.h"
#include "Scene/Fracture.h"
#include "Scene/VirtualGeometry.h"
#include "Scene/MultiMesh.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Scene/CameraRenderTarget.h"
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>
#if defined(_WIN32)
    #include <process.h>
#else
    #include <unistd.h>
#endif
#include "Application.h"
#if defined(__EMSCRIPTEN__)
    #include <emscripten/emscripten.h>
#endif
#include "Core/Input/InputGlyphs.h"
#include "Core/Logging/Log.h"
#include "Core/Input/Input.h"
#include "Core/Audio/AudioEngine.h"
#include "Core/Audio/AudioMixer.h"
#include "Renderer/Renderer.h"
#include "Core/Time/TimeManager.h"
#include "Renderer/TextureStreaming.h"
#include "Core/PhysicsSystem/Physics3D/PhysicsWorld3D.h"
#include "Core/Utils/Platform.h"
#include "Core/Utils/FileSystem.h"
#include "Core/Automation/Automation.h"
#include "Core/Debug/StartupTrace.h"
#include "Renderer/DynamicResolution.h"
#include "Core/Utils/PlayerPrefs.h"
#include "Core/Debug/CrashHandler.h"
#include "Core/Audio/AudioOneShots.h"
#include "Core/Audio/InteractiveMusic.h"
#include "Renderer/AntiAliasing.h"
#include "Renderer/UpscalerSelfTest.h"
#include <chrono>
#include <filesystem>
#include <thread>

#include <GLFW/glfw3.h>

#ifdef CQ_PLATFORM_WINDOWS
    #include <direct.h>
#else
    #include <unistd.h>
#endif

namespace Conqueror
{
    namespace
    {
        bool s_SelfTestPending = false;      // --upscaler-self-test
        std::string s_SelfTestReport;
    }

    Application* Application::s_Instance = nullptr;

    namespace
    {
        std::vector<std::string>& RelaunchCommand()
        {
            static std::vector<std::string> s_Command;
            return s_Command;
        }
    }

    void Application::SetRelaunch(std::vector<std::string> command)
    {
        RelaunchCommand() = std::move(command);
    }

    const std::vector<std::string>& Application::GetRelaunch()
    {
        return RelaunchCommand();
    }

    void Application::RunRelaunch()
    {
        const std::vector<std::string> command = RelaunchCommand();
        if (command.empty())
            return;
        // The automation script is not carried to the new process (the same script would run again and open the project
        // again); tests can give a separate script for the second process with CQ_RELAUNCH_AUTOMATION
        const char* next = std::getenv("CQ_RELAUNCH_AUTOMATION");
        const char* current = std::getenv("CQ_AUTOMATION");
        if (current && *current && !(next && *next))
        {
            CQ_CORE_INFO("Relaunch skipped (automation without CQ_RELAUNCH_AUTOMATION)");
            return;
        }
#if defined(_WIN32)
        _putenv_s("CQ_AUTOMATION", next ? next : "");
        _putenv_s("CQ_RELAUNCH_AUTOMATION", "");
#else
        if (next && *next)
            setenv("CQ_AUTOMATION", next, 1);
        else
            unsetenv("CQ_AUTOMATION");
        unsetenv("CQ_RELAUNCH_AUTOMATION");
#endif
        std::string joined;
        for (const auto& a : command)
            joined += (joined.empty() ? "" : " ") + ("\"" + a + "\"");
        CQ_CORE_INFO("Relaunching: {0}", joined);
        Log::FlushAll();
#if defined(_WIN32)
        std::vector<std::wstring> wide;
        for (const auto& a : command)
        {
            // _wexecv joins the arguments and splits them again: paths with spaces are quoted
            std::wstring w = std::filesystem::path(a).wstring();
            wide.push_back(w.find(L' ') != std::wstring::npos ? L"\"" + w + L"\"" : w);
        }
        std::vector<const wchar_t*> argv;
        for (const auto& w : wide)
            argv.push_back(w.c_str());
        argv.push_back(nullptr);
        _wexecv(std::filesystem::path(command[0]).wstring().c_str(), argv.data());
#elif !defined(CQ_PLATFORM_WEB) && !defined(CQ_PLATFORM_IOS) && !defined(CQ_PLATFORM_ANDROID) && !defined(CQ_PLATFORM_OHOS)
        std::vector<char*> argv;
        for (const auto& a : command)
            argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        execv(command[0].c_str(), argv.data());
#endif
        CQ_CORE_ERROR("Relaunch failed: {0}", joined);
    }

    Application::Application(const ApplicationSpecification& specification)
        : m_Specification(specification)
    {
        CQ_CORE_ASSERT(!s_Instance, "Application already exists!");
        s_Instance = this;
        // A report with a stack trace on crashes (+ a Windows minidump)
        CrashHandler::Install(m_Specification.Name);
        // Built game: --host / --server / --connect <address> starts a multiplayer session
        Net::NetworkSession::SetCommandLine(m_Specification.CommandLineArgs.Count, m_Specification.CommandLineArgs.Args);

        if (!m_Specification.WorkingDirectory.empty())
        {
            #ifdef CQ_PLATFORM_WINDOWS
                int result = _chdir(m_Specification.WorkingDirectory.c_str());
            #else
                int result = chdir(m_Specification.WorkingDirectory.c_str());
            #endif
            if (result != 0)
            {
                CQ_CORE_WARN("Failed to change working directory to: {0}", m_Specification.WorkingDirectory);
            }
        }

        GLProfile::SetRequested(GLProfile::Resolve(m_Specification.CommandLineArgs.Count, m_Specification.CommandLineArgs.Args));
        RendererAPI::SetBackend(RendererAPI::ResolveBackend(m_Specification.CommandLineArgs.Count, m_Specification.CommandLineArgs.Args,
                                                            m_Specification.GraphicsBackend));
        WindowProps windowProps(m_Specification.Name, m_Specification.Width, m_Specification.Height);
        windowProps.Maximized = m_Specification.Maximized;
        windowProps.Visible = !m_Specification.StartHidden;
        m_Window = Scope<Window>(Window::Create(windowProps));
        m_Window->SetEventCallback(CQ_BIND_EVENT_FN(Application::OnEvent));

        Renderer::Init();
        PhysicsWorld3D::InitGlobals();
        if (m_Specification.UseAudio)
        {
            AudioEngine::Init();
            AudioMixer::Get().Init();
        }
        TimeManager::Init();

        std::filesystem::path exePath = Platform::GetProcessPath();
        std::filesystem::path configPath = exePath.parent_path() / "../../Engine/src/Core/Input/default.cqinput";
        std::string resolvedInput = FileSystem::ResolveResourcePath("Engine/src/Core/Input/default.cqinput");
        if (!Input::LoadConfig(resolvedInput))
            Input::LoadConfig(configPath.string());

        m_ImGuiLayer = new ImGuiLayer();
        PushOverlay(m_ImGuiLayer);

        Automation::Init(m_Specification.CommandLineArgs.Count, m_Specification.CommandLineArgs.Args);

        // --simulate-gpu=<preset> (menu / selection rule tests), --upscaler-self-test[=report] (tries the methods, writes the report,
        // quits)
        for (int i = 1; i < m_Specification.CommandLineArgs.Count; ++i)
        {
            const std::string a = m_Specification.CommandLineArgs.Args[i] ? m_Specification.CommandLineArgs.Args[i] : "";
            if (a.rfind("--simulate-gpu=", 0) == 0 && !AntiAliasing::SetSimulatedGPU(a.substr(15)))
                CQ_CORE_WARN("Unknown --simulate-gpu preset '{0}'", a.substr(15));
            if (a == "--upscaler-self-test" || a.rfind("--upscaler-self-test=", 0) == 0)
            {
                s_SelfTestPending = true;
                s_SelfTestReport = a.size() > 21 ? a.substr(21) : std::string();
            }
        }
    }

    Application::~Application()
    {
        UpscalerSelfTest::Cancel();
        // The layers (editor / game scenes) shut down while the audio, physics and render subsystems are
        // still up: so the scene destructors can release audio sources / GPU resources safely
        m_LayerStack.Clear();
        PlayerPrefs::Save();
        Automation::Shutdown();
        // The timeline audio sources before the audio engine
        TimelineSystem::Shutdown();
        AudioOneShots::Shutdown();
        InteractiveMusic::Shutdown();
        if (m_Specification.UseAudio)
            AudioMixer::Get().Shutdown();
        AudioEngine::Shutdown();
        PhysicsWorld3D::ShutdownGlobals();
        // The cached prefab / streamed level template scenes hold GPU resources: release them before the GL
        // context closes
        PrefabSerializer::ClearCache();
        LevelStreaming::ClearCache();
        InputGlyphs::Shutdown();
        Fracture::ClearCache();
        VirtualGeometry::ClearCache();
        MultiMesh::ClearCache();
        CameraRenderTargets::Shutdown();
        Profiling::FrameProfiler::Shutdown();
        Renderer::Shutdown();
    }

    void Application::PushLayer(Layer* layer)
    {
        m_LayerStack.PushLayer(layer);
        layer->OnAttach();
    }

    void Application::PushOverlay(Layer* overlay)
    {
        m_LayerStack.PushOverlay(overlay);
        overlay->OnAttach();
    }

    void Application::Close(bool force)
    {
        if (!force)
            for (auto it = m_LayerStack.rbegin(); it != m_LayerStack.rend(); ++it)
                if (!(*it)->OnCloseRequested())
                    return;
        m_Running = false;
    }

    void Application::OnEvent(Event& e)
    {
        EventDispatcher dispatcher(e);
        dispatcher.Dispatch<WindowCloseEvent>(CQ_BIND_EVENT_FN(Application::OnWindowClose));
        dispatcher.Dispatch<WindowResizeEvent>(CQ_BIND_EVENT_FN(Application::OnWindowResize));

        for (auto it = m_LayerStack.rbegin(); it != m_LayerStack.rend(); ++it)
        {
            if (e.Handled)
                break;
            (*it)->OnEvent(e);
        }
    }

    void Application::Run()
    {
#if defined(__EMSCRIPTEN__)
        // There can be no blocking loop in the browser: every frame is called with requestAnimationFrame (at the display
        // refresh rate). This call does not return (the stack unwinds); when the game closes the loop is cancelled inside
        // RunFrame
        emscripten_set_main_loop_arg([](void* app) { static_cast<Application*>(app)->RunFrame(); }, this, 0, true);
#else
        while (m_Running)
            RunFrame();
#endif
    }

    void Application::RunFrame()
    {
        {
            // Number formatting / parsing depends on the "C" locale ("1.5"). Some libraries (the
            // GTK file dialog, the JVM) call setlocale(LC_ALL, ""): undo it every frame.
            if (const char* numeric = std::setlocale(LC_NUMERIC, nullptr); numeric && std::strcmp(numeric, "C") != 0)
                std::setlocale(LC_NUMERIC, "C");
            // In a Turkish / Azerbaijani LC_CTYPE tolower('I') does not give 'i': cvar / component /
            // extension keys do not match. In that case switch to C.UTF-8, whose case mapping is ASCII
            // (UTF-8 input is kept).
            if (std::tolower('I') != 'i' && !std::setlocale(LC_CTYPE, "C.UTF-8"))
                std::setlocale(LC_CTYPE, "C");

            Profiling::FrameProfiler::BeginFrame();

            float time = (float)glfwGetTime();
            Timestep timestep = time - m_LastFrameTime;
            m_LastFrameTime = time;

            TimeManager::Update(timestep);
            timestep = TimeManager::GetUnscaledDeltaTime();
            Input::Update();
            InputGlyphs::Update();
            Automation::OnFrameBegin();
            // If the automation started a fixed-step recording this frame, the frame's duration is the recording step
            // (TimeManager::SetCaptureDeltaTime)
            timestep = TimeManager::GetUnscaledDeltaTime();
            // Texture Streaming: the mip levels the cameras asked for in the previous frame are applied, finished
            // decodes are uploaded
            TextureStreaming::Tick();

            if (!m_Minimized)
            {
                // Dynamic Resolution: the GPU time of the frame is measured; the automation (tests) keeps the native resolution
                static const bool s_DynamicResolutionOff = [] { if (Automation::IsActive()) DynamicResolution::SetEnabled(false); return true; }();
                (void)s_DynamicResolutionOff;
                DynamicResolution::BeginFrame();
                {
                    CQ_PROFILE_SAMPLE("Update", Other);
                    StartupTrace::Stage stage("layers update (scene / game view render)");
                    for (Layer* layer : m_LayerStack)
                        layer->OnUpdate(timestep);
                }
                // Upscaler Self-Test: the scene was drawn, the UI and the swap not yet. If requested from the command line it
                // starts 5 seconds later, for the splash screen and the scene to load
                if (s_SelfTestPending && time > 5.0f)
                {
                    s_SelfTestPending = false;
                    UpscalerSelfTest::Start(s_SelfTestReport, true);
                }
                UpscalerSelfTest::OnFrameEnd();

                CQ_PROFILE_SAMPLE("GUI", Editor);
                m_ImGuiLayer->Begin();
                {
                    StartupTrace::Stage stage("layers ImGui build");
                    for (Layer* layer : m_LayerStack)
                        layer->OnImGuiRender();
                }
                {
                    CQ_PROFILE_SAMPLE("GUI.Render", Editor);
                    CQ_PROFILE_GPU("GUI");
                    StartupTrace::Stage stage("ImGui draw");
                    m_ImGuiLayer->End();
                }
                DynamicResolution::EndFrame();
            }
            else
            {
                // While minimised: the game logic and simulation continue (a multiplayer server, "Run In
                // Background"), the UI is not drawn. The loop is limited to ~60 Hz so it does not burn the
                // processor.
                {
                    CQ_PROFILE_SAMPLE("Update", Other);
                    for (Layer* layer : m_LayerStack)
                        layer->OnUpdate(timestep);
                }
#if !defined(__EMSCRIPTEN__)
                std::this_thread::sleep_for(std::chrono::milliseconds(16));
#endif
            }

            {
                const auto& stats = Renderer::GetStats();
                using Profiling::Counter;
                Profiling::FrameProfiler::SetCounter(Counter::DrawCalls, stats.DrawCalls);
                Profiling::FrameProfiler::SetCounter(Counter::Triangles, stats.Triangles);
                Profiling::FrameProfiler::SetCounter(Counter::Batches2D, stats.QuadCount);
                Profiling::FrameProfiler::SetCounter(Counter::Lights, stats.LightCount);
                Profiling::FrameProfiler::SetCounter(Counter::TextureMB, stats.TextureMemory);
                Profiling::FrameProfiler::SetCounter(Counter::MeshMB, stats.MeshMemory);
            }
            {
                CQ_PROFILE_SAMPLE("Present (VSync)", VSync);
                StartupTrace::Stage stage("present");
                m_Window->OnUpdate();
            }
            // The project's "Target Frame Rate" (0 = unlimited): wait for the remaining time
            if (const int target = ProjectSettings::Quality().TargetFrameRate; target > 0)
            {
                const double frameTime = 1.0 / (double)target;
                const double elapsed = glfwGetTime() - (double)time;
#if !defined(__EMSCRIPTEN__)
                if (elapsed < frameTime)
                    std::this_thread::sleep_for(std::chrono::duration<double>(frameTime - elapsed));
#else
                (void)elapsed;   // the browser gives frames at the display refresh rate
#endif
            }
            Profiling::FrameProfiler::EndFrame();

            if (Automation::WantsQuit())
                m_Running = false;
#if defined(__EMSCRIPTEN__)
            if (!m_Running)
            {
                CQ_CORE_INFO("Game closed");
                emscripten_cancel_main_loop();
            }
#endif
        }
    }

    bool Application::OnWindowClose([[maybe_unused]] WindowCloseEvent& e)
    {
        Close();
        return true;
    }

    bool Application::OnWindowResize(WindowResizeEvent& e)
    {
        if (e.GetWidth() == 0 || e.GetHeight() == 0)
        {
            if (!m_Minimized)
                CQ_CORE_INFO("Window minimized (simulation continues, rendering paused)");
            m_Minimized = true;
            return false;
        }

        if (m_Minimized)
            CQ_CORE_INFO("Window restored ({0}x{1})", e.GetWidth(), e.GetHeight());
        m_Minimized = false;
        Renderer::OnWindowResize(e.GetWidth(), e.GetHeight());

        return false;
    }
}
