#include "LauncherLayer.h"
#include "ProjectHub.h"
#include "Core/Logging/Log.h"
#include "Core/Application.h"
#include "Core/Base/WindowsSplash.h"
#include <cstdlib>

namespace Conqueror::Launcher
{
    static std::string s_PendingLaunchCommand;

    const std::string& GetPendingLaunchCommand() { return s_PendingLaunchCommand; }

    LauncherLayer::LauncherLayer()
        : Layer("LauncherLayer")
    {
    }

    LauncherLayer::~LauncherLayer() = default;

    void LauncherLayer::OnAttach()
    {
        CQ_CORE_INFO("LauncherLayer: Initializing...");
        
        try
        {
            CQ_CORE_INFO("LauncherLayer: Creating ProjectHub...");
            m_ProjectHub = std::make_unique<Editor::ProjectHub>();
            CQ_CORE_INFO("LauncherLayer: ProjectHub created successfully");
            
            // ProjectHub callback: a project was chosen
            m_ProjectHub->SetProjectOpenCallback([this](const Editor::ProjectInfo& project) {
                OnProjectSelected(project.Path);
            });
            
            CQ_CORE_INFO("LauncherLayer: Initialization complete");
        }
        catch (const std::exception& e)
        {
            CQ_CORE_ERROR("LauncherLayer: Failed to initialize: {0}", e.what());
            throw;
        }
    }

    void LauncherLayer::OnDetach()
    {
    }

    void LauncherLayer::OnUpdate(Timestep /*ts*/)
    {
        // The window starts hidden (Main.cpp); it is shown after a few frames, so no empty white window comes first (counted here, not in the draw: a hidden
        // Vulkan window skips drawing)
        static int s_Frames = 0;
        if (s_Frames < 20 && (!std::getenv("CQ_AUTOMATION") || std::getenv("CQ_REAL_START")))
        {
            ++s_Frames;
            if (s_Frames == 2)
                WindowsSplash::Cover();
            if (s_Frames == 6)
                Application::Get().GetWindow().Show();
            // The loading card stays over the window for a while after it is shown: the first presented frames of a freshly shown window can still be white
            if (s_Frames == 20)
                WindowsSplash::Close();   // the Windows loading card (nothing elsewhere)
        }
        if (m_ProjectHub && m_ProjectHub->ShouldClose())
        {
            s_PendingLaunchCommand = m_ProjectHub->GetLaunchCommand();
            Application::Get().Close();
        }
    }

    void LauncherLayer::OnImGuiRender()
    {
        if (m_ProjectHub)
            m_ProjectHub->OnImGuiRender();
    }

    void LauncherLayer::OnEvent(Event& /*e*/)
    {
    }

    void LauncherLayer::OnProjectSelected(const std::filesystem::path& projectPath)
    {
        CQ_CORE_INFO("Project selected: {0}", projectPath.string());
    }
}
