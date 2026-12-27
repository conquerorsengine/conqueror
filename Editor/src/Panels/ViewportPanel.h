#pragma once
#include "UndoRedo/EditorCommand.h"

#include <vector>

#include "Core/Events/Event.h"
#include "Core/Time/Timestep.h"
#include "Renderer/RHI/Framebuffer.h"
#include "Renderer/PostProcess.h"
#include "Scene/EditorCamera.h"
#include "Scene/Entity.h"
#include "Scene/Scene.h"
#include "Scene/Components.h"

#include <imgui.h>
#include <imgui_internal.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <cmath>
#include <functional>
#include <memory>

namespace Conqueror::Editor
{
    // Before a view's Begin: docked in the editor's main window it draws no background of its own, the window was cleared with that colour already
    // (EditorLayer::SetupDockspace). The dock state is the frame before's; a window that floats draws its background. (ImGuiWindowFlags_NoBackground would
    // take the border along)
    inline void SkipPanelBackground(const char* name)
    {
        const ImGuiWindow* window = ImGui::FindWindowByName(name);
        if (window && window->DockIsActive && window->DockNode && ImGui::DockNodeGetRootNode(window->DockNode)->IsDockSpace() && window->Viewport == ImGui::GetMainViewport())
            ImGui::SetNextWindowBgAlpha(0.0f);
    }

    // The panel's image. While the size changes (until a new frame is drawn) the previous frame is not stretched: since the
    // vertical field of view is fixed it is fitted to the height, the extra width is cropped from the middle, the missing width
    // stays dark. Objects show at their size in the next frame (when pressing Play / opening the editor, the first image was
    // stretched horizontally and looked wide-angled). The item is always full size (mouse, drag-and-drop target). The texture is
    // flipped vertically
    inline void PanelImage(ImTextureID texture, const glm::vec2& textureSize, const ImVec2& size)
    {
        const float textureAspect = textureSize.y > 0.0f ? textureSize.x / textureSize.y : 0.0f;
        const float shownAspect = size.y > 0.0f ? size.x / size.y : 0.0f;
        if (textureAspect <= 0.0f || shownAspect <= 0.0f || std::fabs(textureAspect - shownAspect) < 1e-3f * shownAspect)
        {
            ImGui::Image(texture, size, ImVec2(0, 1), ImVec2(1, 0));
            return;
        }
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        ImGui::Dummy(size);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), IM_COL32(12, 12, 14, 255));
        const float width = size.y * textureAspect;
        if (width >= size.x)
        {
            const float u = 0.5f * size.x / width;
            dl->AddImage(texture, pos, ImVec2(pos.x + size.x, pos.y + size.y), ImVec2(0.5f - u, 1.0f), ImVec2(0.5f + u, 0.0f));
        }
        else
        {
            const float x0 = pos.x + (size.x - width) * 0.5f;
            dl->AddImage(texture, ImVec2(x0, pos.y), ImVec2(x0 + width, pos.y + size.y), ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
        }
    }

    class StatsPanel;

    // The view shading mode (the counterpart of Unity's "Draw Mode")
    enum class ViewportShading : int
    {
        Shaded = 0,
        Wireframe,
        Unlit,
        Normals,
        LightingOnly,
        MetallicRoughness,
        AmbientOcclusion,
        PathTracing,          // Unreal's "Path Tracing" view mode: progressive GPU ray tracing (Renderer/PathTracer.h)
        Metallic,             // 318: separate greyscale views (Unreal Buffer Visualization, Unity HDRP Material > Metal / Smoothness);
        Roughness,            //      appended at the end so the numeric values in saved settings do not change
        Count
    };

    // Context for the editing tools bound to the Viewport (e.g. the Terrain brush)
    struct ViewportToolContext
    {
        glm::vec3 RayOrigin{ 0.0f };
        glm::vec3 RayDirection{ 0.0f, 0.0f, -1.0f };
        bool Hovered = false;
        bool MouseDown = false;       // the left button is held (without Alt)
        bool MouseClicked = false;
        bool MouseReleased = false;
        bool Shift = false, Ctrl = false;
        float DeltaTime = 0.0f;
        ImDrawList* DrawList = nullptr;
        std::function<bool(const glm::vec3& world, ImVec2& screen)> WorldToScreen;
        ImVec2 ViewportMin{ 0.0f, 0.0f }, ViewportMax{ 0.0f, 0.0f };   // screen coordinates (for the tools' scene view overlays)
    };
    // if it returns true the tool used the mouse (selection / gizmo disabled that frame)
    using ViewportToolHook = std::function<bool(const ViewportToolContext&)>;

    class ViewportPanel
    {
    public:
        // additive: clicked with Ctrl/Shift (add to / remove from the selection)
        using SelectionCallback = std::function<void(Entity entity, bool additive)>;

        static constexpr int kGizmoRect = -2;   // Rect Tool (T): outside ImGuizmo, handles in the 2D view

        ViewportPanel();
        glm::vec2 WorldToScreen2D(const glm::vec2& world) const;
        ~ViewportPanel() = default;

        void SetContext(const std::shared_ptr<Scene>& scene) { m_Context = scene; }
        void SetSelectedEntity(Entity entity) { m_SelectedEntity = entity; }
        void SetSelectionCallback(SelectionCallback callback) { m_SelectionCallback = std::move(callback); }
        void SetStatsPanel(StatsPanel* stats, bool* showStats) { m_StatsPanel = stats; m_ShowStats = showStats; }
        void SetToolHook(ViewportToolHook hook) { m_ToolHook = std::move(hook); }

        void OnUpdate(Timestep ts);
        void OnImGuiRender();
        void OnEvent(Event& e);

        glm::vec2 GetViewportSize() const { return m_ViewportSize; }
        const glm::vec2* GetViewportBounds() const { return m_ViewportBounds; }
        bool IsViewportHovered() const { return m_ViewportHovered; }
        // Was the tab visible in the last frame (for the Play/Stop focus switch)
        bool IsTabVisible() const { return m_TabVisible; }
        // 364: if Record was started with the Viewport in front, the image this view shows goes
        // into the recording
        void SetRecordSource(bool on) { m_RecordSource = on; }
        void SetIdleHold(bool on) { m_IdleHoldEnabled = on; m_IdleStableFrames = 0; m_IdleHeldRun = 0; }
        uint64_t GetIdleHeldFrames() const { return m_IdleHeldTotal; }
        std::shared_ptr<Framebuffer> GetFramebuffer() const { return m_Framebuffer; }
        EditorCamera& GetEditorCamera() { return m_EditorCamera; }

        int GetGizmoType() const { return m_GizmoType; }
        void SetGizmoType(int type) { m_GizmoType = type; }

        ViewportShading GetShading() const { return m_Shading; }
        void SetShading(ViewportShading shading) { m_Shading = shading; }
        EditorViewOptions& GetViewOptions() { return m_ViewOptions; }
        PostProcessStack& GetPostProcessStack() { return m_PostStack; }

        // Frame the selected objects (F)
        void FrameSelected();
        // A ray from the mouse position inside the Viewport to the ground (3D: y=0, 2D: z=0); the
        // focus point if not visible
        glm::vec3 DropPointOnGround(const glm::vec2& viewportLocalMouse);
        // Pick an object at a screen point (ImGui screen coordinates); an empty Entity if nothing
        // is hit
        Entity PickAt(const ImVec2& screenPos);
        // Place a Create menu entry on the surface at a screen point (the same as dropping into the Viewport, without a preview; the
        // automation uses it too)
        Entity PlaceCreateEntry(const std::string& id, const ImVec2& screenPos);
        // Drag frame: create the preview / move it onto the surface under the cursor; delivered: dropped (placed, selected, undoable). If
        // not called for a frame the preview is removed (the drag left the view / was cancelled)
        void UpdatePlacementDrag(const std::string& id, const ImVec2& screenPos, bool delivered);

        static const char* GetShadingName(ViewportShading shading);

    private:
        // Drag and place from the Create menu (like Unreal's Place Actors): the surface point and normal under the cursor (the
        // preview object does not count); the object is placed so its bounding box sits on the surface
        bool PlacementPoint(const ImVec2& screenPos, glm::vec3& point, glm::vec3& normal);
        void PlaceOnSurface(Entity e, const glm::vec3& point, const glm::vec3& normal);
        // Liste 6 item 5 (EditorState Collisions, like Roblox Studio): dragging an object, or the move gizmo's centre, keeps it on the
        // surface under the cursor; the move arrows stop where the selection touches another object
        bool CanSurfaceDrag() const;
        void BeginSurfaceDrag(Entity grabbed);
        void UpdateSurfaceDrag();
        float CollisionMoveFraction(const glm::vec3& worldDelta);
        void ClearPlacementPreview(bool destroy);

        void DrawToolbar();
        void DrawOverlays();
        void DrawCanvasBounds(ImDrawList* drawList);
        void DrawSelectionOutline(ImDrawList* drawList);
        void DrawGizmo();
        void DrawViewCube();
        void HandlePicking();
        void Handle2DDrag();
        glm::vec2 ScreenToWorld2D(const ImVec2& screen) const;

        // A world-space line -> screen (with near plane clipping)
        void DrawWorldLine(ImDrawList* drawList, const glm::vec3& a, const glm::vec3& b, ImU32 color, float thickness) const;

    private:
        std::shared_ptr<Conqueror::Scene> m_Context;
        std::shared_ptr<Framebuffer> m_Framebuffer;
        glm::vec2 m_ViewportSize = { 0.0f, 0.0f };
        glm::vec2 m_ViewportBounds[2] = { { 0.0f, 0.0f }, { 0.0f, 0.0f } };

        EditorCamera m_EditorCamera;
        bool m_ViewportFocused = false;
        bool m_ViewportHovered = false;
        bool m_TabVisible = false;
        bool m_RecordSource = false;

        // Dragging a sprite directly in the 2D view / Rect Tool
        enum class Drag2DMode { None, Pending, Move, Resize };
        struct Drag2DItem
        {
            uint64_t Id = 0;
            TransformComponent Old;
            glm::vec2 OldSize{ 0.0f };
            glm::vec2 StartWorld{ 0.0f };
            glm::mat4 ParentInverse{ 1.0f };
        };
        struct Drag2DState
        {
            Drag2DMode Mode = Drag2DMode::None;
            Entity Target;
            ImVec2 Start{ 0, 0 };
            int Handle = -1;
            glm::vec2 StartMin{ 0.0f }, StartMax{ 0.0f }, AxisX{ 1.0f, 0.0f }, AxisY{ 0.0f, 1.0f }, WorldScale{ 1.0f }, GrabOffset{ 0.0f };
            bool UsesSize = false;
            std::vector<Drag2DItem> Items;
        };
        Drag2DState m_Drag2D;

        // Gizmo
        int m_GizmoType = 7; // ImGuizmo::OPERATION::TRANSLATE
        // UI element drag: the starting world position and the starting AnchoredPositions of the
        // selected elements
        bool m_UIDragActive = false;
        glm::vec3 m_UIDragStartWorld{ 0.0f };
        std::vector<std::pair<uint32_t, glm::vec2>> m_UIDragStartAnchors;
        Entity m_SelectedEntity;

        // View options
        ViewportShading m_Shading = ViewportShading::Shaded;
        EditorViewOptions m_ViewOptions;
        ViewportShading m_AppliedShading = ViewportShading::Shaded;   // the mode in the last frame (the temporal history restarts when it changes)
        void ApplyViewportSize(const glm::vec2& size);
        void RenderView(Timestep ts, bool updateScene);
        // RenderView + if the temporal history restarted (coming back from Stop / the tab, an AA change, a camera cut), the same
        // scene state is redrawn for the rest of the jitter cycle: the image comes settled on the first frame, the gaps between the
        // cubes do not flicker (339 / 328)
        void RenderViewWarm(Timestep ts, bool updateScene);
        // Idle hold (Liste 4, weak GPUs): while nothing the image depends on changes and the temporal anti-aliasing has settled, the scene is not drawn
        // again (the shown image is the last drawn one); any input, edit, camera / selection / option change draws every frame again
        bool HoldIdleImage();
        EditorViewOptions m_AppliedViewOptions;   // given to the scene in the last frame (the temporal history restarts when it changes)
        bool m_ViewOptionsApplied = false;
        bool m_ShowSelectionOutline = true;
        bool m_ShowCanvasBounds = true;
        bool m_ShowViewCube = true;
        bool m_AudioMuted = false;
        float m_SavedMasterVolume = 1.0f;

        // Stats overlay
        StatsPanel* m_StatsPanel = nullptr;
        bool* m_ShowStats = nullptr;
        bool m_StatsExpanded = false;

        // Selection (by click)
        SelectionCallback m_SelectionCallback;
        ViewportToolHook m_ToolHook;
        bool m_ToolConsumed = false;
        bool m_PickPending = false;
        ImVec2 m_PickStart{ 0.0f, 0.0f };
        bool m_ImageHovered = false;
        // The selection at the moment the image was drawn (277): if the selection changed this frame after the scene was drawn (a
        // dropped / created / deleted object), the image is redrawn in the same frame; otherwise the new object's gizmo showed for a
        // frame without the object itself
        uint64_t m_RenderedSelectionKey = 0;
        bool m_MouseDownInView[3] = { false, false, false };
        std::vector<uint32_t> m_PrevSelection;
        // The preview of an entry dragged from the Create menu (does not enter the undo record until
        // placed)
        std::string m_PlaceId;
        std::vector<Entity> m_PlaceRoots;
        std::vector<uint32_t> m_PlaceIgnore;
        bool m_SurfaceDrag = false;
        bool m_SurfaceDragArmed = false;
        uint32_t m_SurfaceDragGrabbed = 0;
        std::vector<MoveEntitiesCommand::Move> m_SurfaceDragMoves;
        int m_PlaceSeenFrame = -10;                     // the previous frame's selection (to find the object whose selection was cleared)
        std::vector<std::pair<uint32_t, int>> m_DeselectedGizmos;  // the object whose selection was cleared, the number of frames to report it to TAA as moving   // the left / right / middle button was pressed inside the view (mouse navigation only then)

        // This view's HDR targets + the post-process chain
        PostProcessStack m_PostStack;
        bool m_IdleHoldEnabled = true;
        uint64_t m_IdleHoldSignature = 0;
        uint32_t m_IdleStableFrames = 0;   // drawn frames in a row with an unchanged signature
        uint32_t m_IdleHeldRun = 0;        // held frames since the last drawn one
        uint64_t m_IdleHeldTotal = 0;
        glm::vec2 m_IdleMousePos{ -1.0f, -1.0f };
        uint32_t m_PendingWarmup = 0;   // 386: the remaining draws of the warm-up spread after a size change
        bool m_GridComposited = false;   // the grid was drawn over the final image in the last frame (the opaque draw recording is requested, 355)
    };
}
