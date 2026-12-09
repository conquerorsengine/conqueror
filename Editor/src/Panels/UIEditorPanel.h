#pragma once

#include "Renderer/RHI/Framebuffer.h"
#include "Scene/Entity.h"
#include "Scene/Scene.h"

#include <glm/glm.hpp>
#include <imgui.h>

#include <functional>
#include <unordered_map>
#include <memory>
#include <string>

// UI Editor (199, like Unreal's UMG Designer): screen-space (HUD) canvases are designed here, not in the scene view. A tab next to the
// Viewport / Game: the selected canvas is drawn into a separate framebuffer at its own resolution (presets, DPI scale, a safe area
// preview); zoom / pan, click to select (in sync with the Hierarchy and the Inspector), drag to move, resize with handles, the anchors
// shown, nudging with the arrow keys, the keyboard / gamepad navigation arrows shown. Elements are dropped from the Palette. Tabs:
// Designer | Graph (the canvas's visual script) | Animations (Timeline). The existing Hierarchy / Inspector are used.
namespace Conqueror::Editor
{
    class UIEditorPanel
    {
    public:
        UIEditorPanel();

        void SetContext(const std::shared_ptr<Scene>& scene) { m_Context = scene; }
        // A canvas or a UI element (its canvas is opened)
        bool Open(Entity entityOrCanvas);
        uint64_t GetCanvas() const { return m_Canvas; }
        Entity GetCanvasEntity() const;
        bool IsOpen() const { return m_Open; }
        void Close() { m_Open = false; }
        void Show() { m_Open = true; }

        // Before ImGui: draw the canvas into the framebuffer
        void OnRender();
        void OnImGuiRender();

        // Design (canvas pixels, bottom-left origin)
        glm::ivec2 GetResolution() const { return m_Resolution; }
        void SetResolution(int width, int height);
        void SetSafeZone(int mode) { m_SafeZone = mode; }
        void SetShowNavigation(bool on) { m_ShowNavigation = on; }
        float GetScaleFactor() const;
        Entity PickAt(const glm::vec2& canvasPixel) const;
        // Click: the selectable (button ...) containing the top element first, the inner element when the same place is
        // clicked again
        Entity PickForClick(const glm::vec2& canvasPixel) const;
        // Move / resize the selected element by design pixels (handle: 0..7 corners and edges, -1 move); undoable
        bool MoveSelected(const glm::vec2& deltaPixels);
        bool ResizeSelected(int handle, const glm::vec2& deltaPixels);
        // Add an element from the Palette: under the selected element (otherwise the canvas), at a design
        // pixel (position < 0: in the middle)
        Entity AddElement(const std::string& type, const glm::vec2& canvasPixel = { -1.0f, -1.0f });
        std::string LastImagePath() const { return m_LastShot; }
        bool SaveImage(const std::string& path) const;

        std::function<void(Entity)> OnSelect;
        std::function<void(Entity)> OnOpenGraph;
        std::function<void()> OnOpenAnimations;
        std::function<void()> OnDeleteSelected;

    private:
        void DrawToolbar();
        void DrawDesigner();
        void DrawOverlays(ImDrawList* dl, const glm::vec2& imageMin);
        void DrawNavigation(ImDrawList* dl, const glm::vec2& imageMin);
    public:
        glm::vec4 ElementRect(Entity e) const;   // design pixels: x, y (bottom-left), w, h (from the last design layout)
        // Compute the design surface's layout now (after the commands, without waiting for a frame)
        void Relayout();
    private:
        glm::vec2 ToScreen(const glm::vec2& canvasPixel, const glm::vec2& imageMin) const;
        glm::vec2 ToCanvas(const glm::vec2& screen, const glm::vec2& imageMin) const;
        void BeginEdit(Entity e);
        void SnapshotRects();
        void EndEdit(Entity e, const char* label);

        std::shared_ptr<Scene> m_Context;
        std::shared_ptr<Framebuffer> m_Framebuffer;
        uint64_t m_Canvas = 0;
        bool m_Open = false;
        bool m_Visible = false;
        glm::ivec2 m_Resolution{ 1920, 1080 };
        int m_Preset = 0;
        float m_Dpi = 1.0f;
        int m_SafeZone = 0;               // 0 none, 1 TV (title safe area 90 %), 2 phone notch
        bool m_ShowNavigation = false;
        bool m_ShowAnchors = true;
        int m_Tab = 0;                    // 0 Designer, 1 Graph, 2 Animations
        float m_Zoom = 0.5f;
        bool m_Fit = true;
        glm::vec2 m_Pan{ 0.0f };
        // Dragging
        int m_DragHandle = -2;            // -2 none, -1 move, 0..7 handle
        glm::vec2 m_DragLast{ 0.0f };
        std::shared_ptr<Scene> m_EditBefore;
        uint64_t m_EditEntity = 0;
        std::string m_LastShot;
        // The layout at the design resolution (UUID -> rectangle). The scene view / Game recompute the layout with their own sizes
        // in the same frame; the selection and the handles use this copy
        std::unordered_map<uint64_t, glm::vec4> m_Rects;
    };
}
