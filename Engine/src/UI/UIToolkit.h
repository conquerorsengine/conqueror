#pragma once

#include "Core/Base/Base.h"
#include "Scene/Entity.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Conqueror
{
    class Scene;
    namespace Scripting { class NativeRegistry; }

    // UI Document (the counterpart of Unity UI Toolkit): a .cquxml document + .cquss styles are built into Canvas
    // elements at game start; the layout is computed with flexbox, scripts find elements with UIQuery.
    struct UIDocumentComponent
    {
        std::string Source;             // .cquxml
        std::string PanelSettings;      // .cqpanelsettings
        int SortOrder = 0;

        // Runtime
        struct Item
        {
            uint32_t Entity = 0;
            std::string Type, Name;
            std::vector<std::string> Classes;
        };
        bool Built = false;
        std::vector<Item> Items;
    };

    // GUI Skin component: added to a Canvas, applied to the UI elements under it at game start
    struct UISkinComponent
    {
        std::string Skin;               // .cqguiskin
        bool Applied = false;
    };

    namespace UIToolkit
    {
        constexpr const char* DocumentExtension = ".cquxml";
        constexpr const char* StyleExtension = ".cquss";
        CQ_API void Update(Scene& scene);
        // "#name", ".class" or "Type": the first matching element
        CQ_API Entity Query(Scene& scene, Entity document, const std::string& selector);
        CQ_API std::string NewDocumentTemplate();
        CQ_API std::string NewStyleTemplate();
        void RegisterComponents();
        void RegisterNatives(Scripting::NativeRegistry* vm);
    }
}
