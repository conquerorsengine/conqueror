#pragma once

#include "Core/Base/Base.h"
#include "Scene/Entity.h"

#include <filesystem>
#include <string>

// UI Widget (199, like Unreal's Widget Blueprint / Unity's UI Document): the screen-space UI lives in its own file (.cqwidget, a
// prefab format whose root is a Canvas), only a "UI Widget" component showing it stays in the scene. When the game starts (before the
// scripts) the widget is built under the component; the same HUD is used in every scene. The UI Editor opens the widget in its own
// stage like Prefab Mode (the Hierarchy shows the widget's tree).
namespace Conqueror
{
    class Scene;

    struct UIWidgetComponent
    {
        std::string Widget;       // .cqwidget (project-relative)
        // Runtime
        bool Spawned = false;
    };

    namespace UIWidgets
    {
        constexpr const char* Extension = ".cqwidget";
        // Game start: every UI Widget component builds its widget under it (built ones are skipped)
        CQ_API void InstantiateAll(Scene& scene);
        // A new widget file: Canvas + Canvas Scaler (1920 x 1080 reference)
        CQ_API bool CreateFile(const std::filesystem::path& path);
        // Write a canvas in the scene (with its subtree) into a widget file
        CQ_API bool SaveCanvas(Entity canvas, const std::filesystem::path& path);
        void RegisterComponents();
    }
}
