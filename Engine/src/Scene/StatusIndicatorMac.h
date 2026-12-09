#pragma once

#include <string>
#include <vector>

// The macOS back end of the Status Indicator (StatusIndicatorMac.mm, macOS only; iOS has no menu bar): an NSStatusItem in the
// menu bar. Only the AppKit glue; the mapping to the component, the signals and the script calls are in StatusIndicator.cpp
// (shared with Linux / Windows). All functions are called from the main thread (the AppKit rule); clicks accumulate in the main
// loop (glfwPollEvents -> NSApp).
namespace Conqueror::StatusIndicatorMac
{
    struct Item;

    struct Event
    {
        int Kind = 0;        // 0 click, 1 menu item
        int Button = 0;      // 1 left, 2 right (Ctrl+left too), 3 middle
        int X = 0, Y = 0;    // mouse, desktop point (top-left origin: the screen with the menu bar)
        int Index = -1;      // menu item (index including the separators)
    };

    struct State
    {
        std::string Tooltip;
        bool Visible = false;
        bool InStatusBar = false;   // the item is visible and its button is in the menu bar's window on screen
        std::string Window;         // the button's window: none / hidden / shown
        int IconPixels = 0;         // the icon's pixel width
        int MenuItems = 0;          // separators included
    };

    bool IsMainThread();
    Item* Create();
    void Destroy(Item* item);
    void SetTooltip(Item* item, const std::string& tooltip);
    void SetVisible(Item* item, bool visible);
    void SetIcon(Item* item, const unsigned char* rgba, int width, int height);   // RGBA, row by row from the top, not premultiplied
    void SetMenu(Item* item, const std::vector<std::string>& labels);              // "-" separator
    bool InStatusBar(Item* item);
    std::vector<Event> TakeEvents(Item* item);

    // Test (automation): the button's target / action (performClick) with the given mouse button, the menu
    // item's action (performActionForItemAtIndex); a right click does not open a persistent menu
    bool Click(Item* item, int button);
    bool ChooseMenuItem(Item* item, int index);
    State Read(Item* item);
}
