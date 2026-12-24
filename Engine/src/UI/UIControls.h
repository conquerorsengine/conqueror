#pragma once

#include "Core/Base/Base.h"
#include "UI/UIComponents.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Godot controls (those without a counterpart in Unity UGUI; partly in Unity UI Toolkit): Spin Box, Color Picker and Color Picker
// Button, Menu Button, Popup Menu, Menu Bar, Tab Container, Tab Bar, Split Container, Item List, Tree, Link Button, Progress Bar,
// Accept / Confirmation Dialog, File Dialog, Text Edit, Code Edit and Graph Edit (Graph Node). Each draws itself as a single
// component and handles its own input (with the UISystem draw / input hooks); drop-downs and dialogs are drawn on top of
// everything. Events come in three ways: a UI event (UIGetEvent ...), a Godot signal (Signals) and the object's script method
// (OnXxx).
namespace Conqueror
{
    class Scene;
    class Entity;
    struct UIInputState;

    // ---------------------------------------------------------------- single-line editor (Spin Box, File Dialog, dialog fields)
    struct UILineEditState
    {
        std::string Text;
        int Caret = 0;          // code point
        bool Active = false;
        float Blink = 0.0f;
    };

    struct UISpinBoxComponent
    {
        UISelectableState Selectable;
        float MinValue = 0.0f, MaxValue = 100.0f, Step = 1.0f, Value = 0.0f;
        bool AllowGreater = false, AllowLesser = false;
        std::string Prefix, Suffix;
        float FontSize = 24.0f;
        bool Editable = true;
        std::string OnValueChanged;
        // Runtime
        bool ChangedThisFrame = false;
        int HeldArrow = 0;      // 1 up, -1 down (repeats while held)
        float RepeatTimer = 0.0f;
        UILineEditState Edit;
    };

    struct UIColorPickerComponent
    {
        UISelectableState Selectable;
        glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
        bool EditAlpha = true;
        bool ShowHex = true;
        std::string OnColorChanged;
        // Runtime
        float Hue = 0.0f, Saturation = 0.0f, ValueHSV = 1.0f;
        int DragPart = 0;       // 1 the saturation / value square, 2 hue, 3 alpha
        bool ChangedThisFrame = false;
    };

    struct UIColorPickerButtonComponent
    {
        UISelectableState Selectable;
        glm::vec4 Color{ 1.0f, 1.0f, 1.0f, 1.0f };
        bool EditAlpha = true;
        std::string OnColorChanged;
        // Runtime
        bool Open = false;
        float Hue = 0.0f, Saturation = 0.0f, ValueHSV = 1.0f;
        int DragPart = 0;
        bool ChangedThisFrame = false;
    };

    // Menu item: "-" separator, "[x] Name" checked, "!Name" disabled (Godot PopupMenu add_item / add_check_item /
    // set_item_disabled)
    struct UIMenuButtonComponent
    {
        UISelectableState Selectable;
        std::string Text = "Menu";
        std::vector<std::string> Items{ "New", "Open", "-", "Quit" };
        float FontSize = 24.0f;
        bool Flat = true;
        std::string OnItemPressed;
        // Runtime
        bool Open = false;
        int Hovered = -1;
        int LastPressed = -1;
    };

    struct UIPopupMenuComponent
    {
        std::vector<std::string> Items{ "Cut", "Copy", "Paste" };
        float FontSize = 24.0f;
        bool HideOnItemSelection = true;
        std::string OnItemPressed;
        // Runtime: opened from a script (PopupMenuShow), the position in the object's local
        // coordinates
        bool Visible = false;
        glm::vec2 Position{ 0.0f };
        int Hovered = -1;
        int LastPressed = -1;
    };

    struct UIMenuBarComponent
    {
        struct Menu { std::string Title; std::vector<std::string> Items; };
        std::vector<Menu> Menus{ { "File", { "New", "Open", "-", "Quit" } }, { "Edit", { "Undo", "Redo" } }, { "Help", { "About" } } };
        float FontSize = 22.0f;
        std::string OnItemPressed;
        // Runtime
        int OpenMenu = -1;
        int Hovered = -1;
        int LastMenu = -1, LastItem = -1;
    };

    // Tab Container: the children are the tabs (name = the tab title), only the selected tab is visible and fills the
    // content area
    struct UITabContainerComponent
    {
        int CurrentTab = 0;
        bool TabsVisible = true;
        float TabHeight = 44.0f;
        float FontSize = 22.0f;
        std::string OnTabChanged;
        // Runtime
        int TabCount = 0;
        int HoveredTab = -1;
        bool ChangedThisFrame = false;
    };

    struct UITabBarComponent
    {
        std::vector<std::string> Tabs{ "Tab 1", "Tab 2", "Tab 3" };
        int CurrentTab = 0;
        float FontSize = 22.0f;
        bool CloseButtons = false;
        std::string OnTabChanged;
        // Runtime
        int HoveredTab = -1;
        bool ChangedThisFrame = false;
    };

    // Split Container: the first two children fill the two panes, the grabber between them is
    // dragged
    struct UISplitContainerComponent
    {
        bool Vertical = false;            // false: side by side (HSplitContainer), true: one above the other (VSplitContainer)
        float SplitRatio = 0.5f;
        float MinPaneSize = 40.0f;
        bool Collapsed = false;
        bool DraggerVisible = true;
        float DraggerThickness = 10.0f;
        std::string OnDragged;
        // Runtime
        bool Dragging = false;
    };

    struct UIItemListComponent
    {
        struct ListItem { std::string Text; std::string Icon = {}; bool Disabled = false; };
        std::vector<ListItem> Items{ { "Item 1" }, { "Item 2" }, { "Item 3" } };
        int SelectMode = 0;               // 0 Single, 1 Multi
        std::vector<int> Selected;
        float FontSize = 22.0f;
        float RowHeight = 0.0f;           // 0: from the font size
        int MaxColumns = 1;
        bool AllowReselect = false;
        std::string OnItemSelected;
        // Runtime
        float ScrollOffset = 0.0f;
        int Hovered = -1;
        double LastClickTime = -10.0;
        int LastClickItem = -1;
        int LastActivated = -1;
        bool ChangedThisFrame = false;
    };

    // Tree: a flat list, each item's depth; an item with children folds
    struct UITreeComponent
    {
        struct TreeItem { std::string Text; int Depth = 0; bool Collapsed = false; };
        std::vector<TreeItem> Items{ { "Root", 0 }, { "Child A", 1 }, { "Child B", 1 }, { "Grandchild", 2 } };
        bool HideRoot = false;
        float FontSize = 22.0f;
        float Indent = 22.0f;
        std::string OnItemSelected;
        // Runtime
        int Selected = -1;
        int Hovered = -1;
        float ScrollOffset = 0.0f;
        double LastClickTime = -10.0;
        int LastActivated = -1;
        bool ChangedThisFrame = false;
    };

    struct UILinkButtonComponent
    {
        UISelectableState Selectable;
        std::string Text = "Link";
        std::string Uri;                  // if not empty, opens in the browser when clicked
        int Underline = 0;                // 0 Always, 1 On Hover, 2 Never
        glm::vec4 Color{ 0.26f, 0.55f, 0.98f, 1.0f };
        float FontSize = 24.0f;
        std::string OnClick;
        // Runtime
        int Clicks = 0;
    };

    struct UIProgressBarComponent
    {
        float MinValue = 0.0f, MaxValue = 100.0f, Value = 0.0f;
        bool ShowPercentage = true;
        int FillMode = 0;                 // 0 Begin To End, 1 End To Begin, 2 Top To Bottom, 3 Bottom To Top
        bool Indeterminate = false;
        glm::vec4 FillColor{ 0.26f, 0.59f, 0.98f, 1.0f };
        glm::vec4 BackgroundColor{ 0.86f, 0.87f, 0.9f, 1.0f };
        float FontSize = 20.0f;
        // Runtime
        float Phase = 0.0f;
    };

    // Accept / Confirmation Dialog: a modal panel (the background darkens, the rest of the UI
    // cannot be clicked)
    struct UIDialogComponent
    {
        int Kind = 0;                     // 0 Accept, 1 Confirmation
        std::string Title = "Alert!";
        std::string Text = "Are you sure?";
        std::string OkText = "OK";
        std::string CancelText = "Cancel";
        bool Visible = false;
        glm::vec2 Size{ 520.0f, 240.0f };
        float FontSize = 24.0f;
        bool HideOnOk = true;
        std::string OnConfirmed;
        // Runtime
        int Hovered = -1;                 // 0 OK, 1 Cancel, 2 close
        int Confirmed = 0, Canceled = 0;
    };

    struct UIFileDialogComponent
    {
        int FileMode = 0;                 // 0 Open File, 1 Open Files, 2 Open Dir, 3 Save File
        int Access = 0;                   // 0 User Data, 1 Project / Game Data, 2 File System
        std::string Title = "Open a File";
        std::string RootSubfolder;
        std::string Filters;              // "*.png, *.jpg" (empty: all)
        bool Visible = false;
        glm::vec2 Size{ 720.0f, 520.0f };
        float FontSize = 22.0f;
        std::string OnFileSelected;
        // Runtime
        std::string CurrentDir;           // relative to the access root
        std::vector<std::string> Entries; // "/name" a folder, "name" a file
        std::vector<int> Selected;
        float ScrollOffset = 0.0f;
        int Hovered = -1;
        int HoveredButton = -1;
        UILineEditState FileName;
        std::string LastSelected;         // the last chosen full path(s), with ";"
        bool NeedsRefresh = true;
        double LastClickTime = -10.0;
    };

    // Text Edit / Code Edit (Godot): a multi-line editor. Code Edit adds line numbers, syntax colours, auto-indent and bracket closing
    struct UITextEditComponent
    {
        UISelectableState Selectable;
        std::string Text;
        bool Editable = true;
        bool CodeEditor = false;          // Code Edit
        bool LineNumbers = true;
        bool HighlightSyntax = true;
        bool AutoBraceCompletion = true;
        bool AutoIndent = true;
        std::string Keywords = "if else for while return var func class using true false null break continue";
        float FontSize = 22.0f;
        std::string Placeholder;
        std::string OnTextChanged;
        // Runtime
        int CaretLine = 0, CaretColumn = 0;
        bool Focused = false;
        float Blink = 0.0f;
        float ScrollY = 0.0f, ScrollX = 0.0f;
        bool ChangedThisFrame = false;
    };

    // Graph Edit: places the Graph Node children with pan / zoom and draws the connections; dragging from an output port to an
    // input port gives connection_request (the connection is added if Auto Connect is on)
    struct UIGraphEditComponent
    {
        struct Connection { uint64_t From = 0; int FromPort = 0; uint64_t To = 0; int ToPort = 0; };
        std::vector<Connection> Connections;
        glm::vec2 ScrollOffset{ 0.0f };
        float Zoom = 1.0f;
        bool ShowGrid = true;
        bool AutoConnect = true;
        std::string OnConnectionRequest;
        // Runtime
        bool Panning = false;
        glm::vec2 PanStart{ 0.0f }, PanOrigin{ 0.0f };
        uint64_t DragFrom = 0;
        int DragFromPort = -1;
        glm::vec2 DragPoint{ 0.0f };
        uint64_t MovingNode = 0;
        glm::vec2 MoveGrab{ 0.0f };
    };

    struct UIGraphNodeComponent
    {
        std::string Title = "Node";
        glm::vec2 PositionOffset{ 40.0f, 40.0f };   // In the Graph Edit content (from the top left, + down)
        int InputPorts = 1, OutputPorts = 1;
        glm::vec4 TitleColor{ 0.30f, 0.45f, 0.75f, 1.0f };
        bool Draggable = true;
        bool Selected = false;
    };

    namespace UIDraw
    {
        // UISystem's drawing helpers (element local: bottom-left origin, y up; canvas units)
        CQ_API void Rect(const glm::mat4& m, glm::vec2 mn, glm::vec2 mx, const glm::vec4& color);
        CQ_API void RoundRect(const glm::mat4& m, glm::vec2 mn, glm::vec2 mx, float radius, const glm::vec4& color);
        CQ_API void Triangle(const glm::mat4& m, glm::vec2 a, glm::vec2 b, glm::vec2 c, const glm::vec4& color);
        CQ_API void Line(const glm::mat4& m, glm::vec2 a, glm::vec2 b, float thickness, const glm::vec4& color);
        CQ_API void Image(const glm::mat4& m, glm::vec2 mn, glm::vec2 mx, const std::string& texturePath, const glm::vec4& color);
        // alignH: 0 left, 1 centre, 2 right; alignV: 0 top, 1 middle, 2 bottom
        CQ_API void Text(const glm::mat4& m, glm::vec2 mn, glm::vec2 mx, const std::string& text, float fontSize, const glm::vec4& color,
                         int alignH = 0, int alignV = 1, bool wrap = false);
        CQ_API float TextWidth(const std::string& text, float fontSize);
        CQ_API float LineHeight(float fontSize);
        // Code point index -> x (single line)
        CQ_API float CaretX(const std::string& text, int codepoint, float fontSize);
        CQ_API int CodepointAt(const std::string& text, float x, float fontSize);
        // Clip to the element's local rectangle (intersects the element's own clip); PopClip returns to
        // the element's clip
        CQ_API void PushClip(const glm::mat4& m, glm::vec2 mn, glm::vec2 mx);
        CQ_API void PopClip();
    }

    namespace UIControls
    {
        UISelectableState* GetSelectable(Entity e);
        bool IsRaycastTarget(Entity e);
        void Draw(Entity e, const glm::mat4& m, glm::vec2 size, const glm::vec4& tint);
        // Drop-downs, the colour picker, dialogs (on top of everything)
        void DrawOverlay(Entity e, const glm::mat4& m, glm::vec2 size);
        bool OverlayHit(Entity e, const glm::mat4& m, glm::vec2 size, glm::vec2 canvasPoint, glm::vec2& local);
        bool HasOverlay(Entity e);
        void OverlayPress(Scene& scene, Entity e, glm::vec2 local, glm::vec2 size, bool& wantsFocus);
        void OverlayDrag(Scene& scene, Entity e, glm::vec2 local, glm::vec2 size);
        void OverlayRelease(Scene& scene, Entity e, glm::vec2 local, glm::vec2 size);
        void OverlayHover(Entity e, glm::vec2 local, glm::vec2 size, bool inside);
        void CloseOverlays(Scene& scene, Entity except);
        // Normal input (true: handled). wantsFocus: the keyboard should come to this control
        bool OnPress(Scene& scene, Entity e, glm::vec2 local, glm::vec2 size, bool& wantsFocus);
        void OnDrag(Scene& scene, Entity e, glm::vec2 local, glm::vec2 size);
        void OnRelease(Scene& scene, Entity e, glm::vec2 local, glm::vec2 size, bool inside);
        void OnHover(Entity e, glm::vec2 local, glm::vec2 size, bool inside);
        bool OnScroll(Scene& scene, Entity e, float delta);
        bool WantsKeyboard(Entity e);
        void OnKeyboard(Scene& scene, Entity e, const UIInputState& input, float dt);
        void Unfocus(Entity e);
        void Update(Scene& scene, float dt);
        // Layout: the child rectangles (x, y, w, h; z < 0 free), the hidden children, the children's base matrix
        void LayoutChildren(Entity parent, glm::vec2 parentSize, const std::vector<Entity>& children, std::vector<glm::vec4>& forced,
                            std::vector<bool>& hidden);
        bool ChildTransform(Entity parent, glm::vec2 parentSize, glm::mat4& childBase);
        // The active control (itself or the first of its ancestors)
        Entity FindControl(Entity e);
        // Deferred signals and script methods (at the end of the UI update)
        void FlushEvents(Scene& scene);
        void RegisterComponents();
        // GameObject > UI > Controls: create the control (and its sample children); an unknown type: an
        // empty entity
        Entity CreateElement(Scene& scene, const std::string& type, Entity parent);
    }
}
