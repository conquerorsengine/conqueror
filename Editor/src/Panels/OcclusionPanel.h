#pragma once

#include "Scene/OcclusionCulling.h"

#include <string>

namespace Conqueror { class Scene; }

namespace Conqueror::Editor
{

    // Window > Occlusion Culling (Unity): bake settings, Bake / Clear, visualisation
    class OcclusionPanel
    {
    public:
        void SetContext(Scene* scene) { m_Context = scene; }
        void OnImGuiRender(bool* open);
        // Every frame (even with the window closed): advances a running bake
        void Tick();
        bool StartBake(std::string& error);
        void Clear();
        bool IsBaking() const { return m_Baker.IsRunning(); }
        OcclusionBakeSettings& Settings() { return m_Settings; }
        const std::string& Status() const { return m_Status; }

    private:
        // Object tab (Unity): the object list with a scene filter (All / Renderers / Occlusion Areas), the selected Mesh
        // Renderer's Static / Occluder Static / Occludee Static setting, the size of the selected Occlusion Area / Portal, a
        // new Occlusion Area
        void DrawObjectTab();
        int m_ObjectFilter = 0;   // 0 All, 1 Renderers, 2 Occlusion Areas
        Scene* m_Context = nullptr;
        Scene* m_BakeScene = nullptr;
        OcclusionBaker m_Baker;
        OcclusionBakeSettings m_Settings;
        std::string m_Status;
    };
}
