#pragma once

#include "Scene/Scene.h"
#include "Scene/Entity.h"

#include <imgui.h>

#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace Conqueror::Editor
{
    class HierarchyPanel
    {
    public:
        HierarchyPanel(const std::shared_ptr<Scene>& scene);
        ~HierarchyPanel() = default;

        void OnImGuiRender();
        void SetContext(const std::shared_ptr<Scene>& scene);
        void SetSelectionChangedCallback(std::function<void(Entity)> callback) { m_SelectionChangedCallback = callback; }
        // Double click / the "Frame" menu: frame it in the view
        void SetFrameCallback(std::function<void(Entity)> callback) { m_FrameCallback = callback; }
        void SetSceneName(const std::string& name) { m_SceneName = name; }

        Entity GetSelectedEntity() const { return m_SelectionContext; }
        void SetSelectedEntity(Entity entity);
        void StartRename(Entity entity);

        // The create menu (shared by the Hierarchy "+" button, the right click and the GameObject
        // menu). If parent is valid the new object becomes its child. Returns the created entity.
        static Entity DrawCreateMenuItems(Scene* scene, Entity parent);
        // Prefab Mode (218): a breadcrumb bar above the Hierarchy (back, prefab name, Auto Save, Save); not drawn
        // if empty
        static inline std::function<void()> s_DrawStageHeader;
        // 199: true if the double-clicked entity was opened in the UI Editor (a screen canvas / UI
        // element)
        static inline std::function<bool(Entity)> s_OpenInUIEditor;
        // The entries the search box in the Create menu would find ("3D Object / Cube"), for tests
        static std::vector<std::string> SearchCreateEntries(const std::string& query);
        // Dragging a Create entry and dropping it into the Viewport (like Unreal's Place Actors). Preview: while dragging, the preview sits
        // on the surface under the cursor; OnDrop: created when dropped (grids with child objects); None: not draggable (UI elements are
        // placed relative to the canvas, terrain relative to the scene)
        enum class CreatePlacement { Preview, OnDrop, None };
        // id: the drag payload (menu path + label, \x1f separated) or, in automation, the path without icons separated by "/"
        // ("3D Object/Cube")
        static CreatePlacement GetCreatePlacement(const std::string& id);
        static Entity CreateFromEntry(Scene* scene, const std::string& id, Entity parent = {});
        // Once per frame (after the menus are drawn): keeps a Create drag that started in a menu going after the menu closes
        static void UpdateCreateDrag();

        // Component icons (shared by the Hierarchy and the Inspector)
        struct ComponentIcon
        {
            const char* Icon{};
            ImVec4 Color;
            const char* Name{};
        };
        static ComponentIcon GetPrimaryIcon(Entity entity);
        static void GetComponentIcons(Entity entity, std::vector<ComponentIcon>& out);

    private:
        void DrawToolbar();
        void DrawEntityNode(Entity entity, int depth);
        void DrawFilteredList();
        void DrawEntityContextMenu(Entity entity, bool& deleted);
        void HandleRowClick(Entity entity);
        void Select(Entity entity);
        bool IsDescendant(Entity parent, Entity potentialDescendant);
        bool MatchesFilter(Entity entity) const;
        std::vector<Entity> GetRootEntities() const;

    private:
        std::shared_ptr<Scene> m_Context;
        Entity m_SelectionContext;
        std::function<void(Entity)> m_SelectionChangedCallback;
        std::function<void(Entity)> m_FrameCallback;
        std::string m_SceneName = "Scene";

        // Search
        char m_Filter[128] = "";

        // Range selection with Shift: the visible order of the previous frame
        std::vector<Entity> m_VisibleOrder;
        std::vector<Entity> m_VisibleOrderBuilding;
        Entity m_RangeAnchor;

        // Scroll to the selected entity (when selected from the viewport)
        Entity m_ScrollTo;
        Entity m_LastSelected;
        std::unordered_set<uint32_t> m_ForceOpen;

        // Rename state
        bool m_IsRenaming = false;
        // Revert destroys and recreates the entity: applied after the menu drawing ends
        Entity m_PendingPrefabRevert;
        Entity m_RenameEntity;
        char m_RenameBuffer[256] = "";
        int m_RenameFrame = 0;
    };
}
