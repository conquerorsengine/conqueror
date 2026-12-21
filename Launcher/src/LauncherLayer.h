#pragma once

#include "Core/Layer.h"
#include <memory>
#include <filesystem>

namespace Conqueror
{
    namespace Editor { class ProjectHub; }
}

namespace Conqueror::Launcher
{
    const std::string& GetPendingLaunchCommand();
#if defined(_WIN32)
    void LaunchEditorNow(const std::string& launchCmd);   // Main.cpp
    void SuperviseEditorStart();                         // Main.cpp: waits for the editor's first frame, starts it once more if it died before
#endif

    class LauncherLayer : public Layer
    {
    public:
        LauncherLayer();
        // Destructor in the .cpp: ProjectHub is a complete type there (unique_ptr cannot delete an incomplete type, libc++ treats it as an error)
        ~LauncherLayer() override;

        void OnAttach() override;
        void OnDetach() override;
        void OnUpdate(Timestep ts) override;
        void OnImGuiRender() override;
        void OnEvent(Event& e) override;

    private:
        void OnProjectSelected(const std::filesystem::path& projectPath);

    private:
        std::unique_ptr<Editor::ProjectHub> m_ProjectHub;
    };
}
