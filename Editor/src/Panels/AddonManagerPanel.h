#pragma once

#include <filesystem>
#include <functional>
#include <string>

namespace Conqueror::Editor
{
    // Addon Manager (Unity Package Manager / Blender Add-ons): installed and catalog addons, details,
    // enable / install / remove / update, create a new addon, edit the script, open the folder.
    class AddonManagerPanel
    {
    public:
        void OnImGuiRender(bool* open);
        // Open a file in the code editor (bound by EditorLayer)
        std::function<void(const std::filesystem::path&)> OpenFile;

        void Select(const std::string& id, bool catalog) { m_SelectedId = id; m_ShowCatalog = catalog; }

    private:
        void DrawList();
        void DrawDetails();

        bool m_ShowCatalog = false;
        std::string m_SelectedId;
        std::string m_Search;
        std::string m_NewName = "My Addon";
        std::string m_ConfirmUninstall;
        std::string m_LastError;
    };
}
