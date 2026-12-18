#pragma once

#include <string>
#include <vector>

#include "Core/Base/Base.h"
#include "Core/Base/Base.h"
#include "Core/Base/Window.h"
#include "Core/LayerStack.h"
#include "Core/Events/Event.h"
#include "Core/Events/ApplicationEvent.h"
#include "Core/ImGui/ImGuiLayer.h"

namespace Conqueror
{
    struct ApplicationCommandLineArgs
    {
        int Count = 0;
        char** Args = nullptr;

        const char* operator[](int index) const
        {
            CQ_CORE_ASSERT(index < Count);
            return Args[index];
        }
    };

    struct ApplicationSpecification
    {
        std::string Name = "Conqueror Application";
        std::string WorkingDirectory;
        ApplicationCommandLineArgs CommandLineArgs;
        uint32_t Width = 1920;
        uint32_t Height = 1080;
        std::string GraphicsBackend = "Auto";   // "Auto" / "OpenGL" / "Vulkan" (the command line and CQ_RENDERER take precedence)
        // The window opens maximized (editor): the window manager gives the final size on the first frame, the layout is built once at
        // the right size (259)
        bool Maximized = false;
        // The main window starts hidden (editor: a separate splash window shows while the project loads, shown on the
        // first frame) (270)
        bool StartHidden = false;
        // false: no audio engine / mixer (the Launcher plays no sound; starting the audio device took 1.7 s on a slow laptop)
        bool UseAudio = true;
    };

    class CQ_API Application
    {
    public:
        Application(const ApplicationSpecification& specification);
        virtual ~Application();

        void Run();
        // A single frame of the main loop (Web: the browser calls it on every animation frame; iOS: CADisplayLink on the
        // display refresh)
        void RunFrame();
        bool IsRunning() const { return m_Running; }
        bool IsMinimized() const { return m_Minimized; }   // the window has no size: nothing is rendered (the simulation goes on)
        // force=false: the layers are asked (stays open if one refuses); true: close
        // unconditionally
        void Close(bool force = false);

        void OnEvent(Event& e);

        void PushLayer(Layer* layer);
        void PushOverlay(Layer* overlay);

        Window& GetWindow() { return *m_Window; }

        ImGuiLayer* GetImGuiLayer() { return m_ImGuiLayer; }

        static Application& Get() { return *s_Instance; }
        static bool Exists() { return s_Instance != nullptr; }

        // The process main starts instead once the application closes (executable + arguments). The editor reopens itself with
        // the new project on "Open Project" / "New Project" (like Unity, Unreal and Godot): switching projects in the same
        // process carried the old project's state (the scene Prefab Mode had stored, the search text, caches) (303). Empty: no
        // restart
        static void SetRelaunch(std::vector<std::string> command);
        static const std::vector<std::string>& GetRelaunch();
        // main calls it: replaces the process with the new command if requested (POSIX execv / Windows _wexecv); does
        // not return on success
        static void RunRelaunch();

        const ApplicationSpecification& GetSpecification() const { return m_Specification; }

    private:
        bool OnWindowClose(WindowCloseEvent& e);
        bool OnWindowResize(WindowResizeEvent& e);

    private:
        ApplicationSpecification m_Specification;
        Scope<Window> m_Window;
        ImGuiLayer* m_ImGuiLayer;
        bool m_Running = true;
        bool m_Minimized = false;
        LayerStack m_LayerStack;
        float m_LastFrameTime = 0.0f;

    private:
        static Application* s_Instance;
    };

    // To be defined in CLIENT
    Application* CreateApplication(ApplicationCommandLineArgs args);
}
