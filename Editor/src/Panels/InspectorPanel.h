#pragma once

#include "Scene/Entity.h"

#include <functional>
#include <memory>
#include <string>

namespace Conqueror { struct ParticleSystemComponent; }

namespace Conqueror::Editor
{
    // Particle System settings UI (the component and the .cqparticle asset)
    void DrawParticleSystemUI(ParticleSystemComponent& ps);

    class InspectorPanel
    {
    public:
        InspectorPanel() = default;
        ~InspectorPanel() = default;

        void OnImGuiRender();

        // Sprite Renderer -> "Open Sprite Editor" (bound by EditorLayer)
        static std::function<void(const std::string&)> s_OpenSpriteEditor;
        // Open the Input Actions window with this asset (Inspector > Edit Asset)
        static std::function<void(const std::string&)> s_OpenInputActions;
        // Draw the fields of a registered component type on an object independent of the scene (e.g. a Volume Profile asset); true
        // when it changes
        static bool DrawObjectFields(const std::string& componentType, void* object, const std::function<bool(const std::string&)>& include);
        static std::function<void(const std::string&)> s_OpenCodeEditor;
        // The scene the undo commands keep (bound by EditorLayer)
        static std::function<std::shared_ptr<class Scene>()> s_SharedScene;
        static inline std::function<void(Entity)> s_SaveCanvasAsWidget;   // 199: canvas -> UI Widget file
        void SetSelectedEntity(Entity entity);
        Entity GetSelectedEntity() const { return m_SelectionContext; }
        void SetContext(class Scene* scene) 
        { 
            m_Context = scene;
            // Drop a selection that belongs to another scene (the selection is kept when the same
            // scene is bound again)
            if (m_SelectionContext.GetScene() != scene)
                m_SelectionContext = {};
        }

    private:
        std::string m_NativeCompileLog;      // the Native Script "Compile Now" result
        bool m_NativeCompileOk = false;
        void DrawComponents(Entity entity);
        void DrawConquerorScripts(Entity entity);
        
        template<typename T>
        void DrawAddComponentEntry(const std::string& entryName);

        // Undo: a copy of the selected entity when an edit starts, one step if it changed when it
        // ends
        bool IsInspectorHovered() const;
        void BeginUndoCapture();
        void EndUndoCapture();

    private:
        Entity m_SelectionContext;
        class Scene* m_Context = nullptr;

        unsigned int m_WindowID = 0;
        bool m_UndoPending = false;
        uint64_t m_UndoEntityUUID = 0;
        std::shared_ptr<class Scene> m_UndoBefore;
        std::string m_UndoBeforeText;
    };
}
