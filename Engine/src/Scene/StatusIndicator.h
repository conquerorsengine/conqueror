#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Status Indicator (Godot 4.3 StatusIndicator; not in Unity / Unreal): an icon in the system tray (notification area) while the
// game runs. Icon, tooltip and menu items; a click gives the "pressed" signal (button, position) and OnStatusIndicatorPressed in
// scripts, choosing a menu item gives "menu_item_pressed" and OnStatusMenuItemPressed. Linux / BSD: D-Bus StatusNotifierItem +
// com.canonical.dbusmenu (KDE, XFCE, LXQt, the AppIndicator extension on GNOME), Windows: Shell_NotifyIcon, macOS: an
// NSStatusItem in the menu bar (StatusIndicatorMac.mm). libdbus is loaded at run time. iOS / iPadOS have no menu bar or tray
// (not supported).
namespace Conqueror
{
    class Scene;

    struct StatusIndicatorComponent
    {
        std::string Icon;                       // texture (the engine icon if empty)
        std::string Tooltip = "Game";
        bool Visible = true;
        std::vector<std::string> MenuItems;     // "-" separator

        // Runtime
        void* Native = nullptr;
        bool Registered = false;                // registered with the tray host (the icon does not show otherwise)
        int Presses = 0;
        int LastButton = 0;                     // 1 left, 2 right, 3 middle (Godot MouseButton)
        glm::vec2 LastPosition{ 0.0f };
        int LastMenuItem = -1;
    };

    namespace StatusIndicators
    {
        CQ_API void Update(Scene& scene);
        CQ_API void ForgetScene(Scene* scene);
        CQ_API bool Supported();
        // Test (automation): on Linux it sends a request to our own service from a separate D-Bus connection, the replies are
        // read on the next frames; on macOS it presses the button / menu item through AppKit and reads the values from the
        // NSStatusItem
        CQ_API bool ProbeSend(Scene& scene, uint32_t entity, const std::string& request, int argument = 0);
        CQ_API bool ProbeValue(const std::string& key, std::string& out);
    }

    void RegisterStatusIndicatorComponents();
}
