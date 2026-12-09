#pragma once

#include "Core/Base/Base.h"

#include <filesystem>
#include <string>
#include <vector>

namespace Conqueror
{
    // Like Unity's SceneManager: scripts request a scene load, the host layer (the editor's Play mode or the
    // built game) loads and runs the new scene at the end of the frame. Scenes are indexed in the order of
    // the Build Settings list; they can be requested by name ("Level2"), by project-relative path or by
    // index.
    class CQ_API SceneManager
    {
    public:
        // Requests are processed at the end of the frame; false if it cannot be resolved
        // (GetLastError)
        static bool RequestLoad(const std::string& nameOrPath);
        static bool RequestLoadIndex(int index);
        static bool RequestReload();
        static bool HasPendingLoad();
        static std::filesystem::path TakePendingLoad();

        // Quit the game (Play stops in the editor)
        static void RequestQuit();
        static bool TakeQuitRequest();

        // Build list (enabled scenes, project-relative)
        static std::vector<std::string> GetBuildScenes();
        static int GetSceneCount();

        // The host layer reports the scene it loaded
        static void SetActiveScenePath(const std::filesystem::path& path);
        static const std::filesystem::path& GetActiveScenePath();
        static std::string GetActiveSceneName();
        static int GetActiveSceneIndex();

        static std::filesystem::path Resolve(const std::string& nameOrPath);
        static const std::string& GetLastError();
        static void Reset();
    };
}
