#pragma once

#include "Core/Base/Base.h"
#include "Scene/Entity.h"
#include "Renderer/PostProcess.h"

#include <imgui.h>

#include <memory>
#include <string>

struct ImNodesContext;

namespace Conqueror { class Material; class Framebuffer; }

namespace Conqueror::Editor
{
    class ShaderEditorPanel
    {
    public:
        ShaderEditorPanel();
        ~ShaderEditorPanel();
        // Palette (199): node type names; add a node (in the middle of the open graph, on the next draw)
        static const char* NodeTypeName(int type);
        static int NodeTypeCount();
        void QueuePaletteNode(int type) { m_PalettePending.push_back(type); }
        bool HasOpenGraph() const { return m_HadMaterial; }

        void SetContext(class Scene* scene);
        void SetSelectedEntity(Entity entity);
        // Edit a .cqmat asset (Content Browser double click / Inspector "Shader Graph"); empty path = the selected
        // object
        void SetMaterialAsset(const std::string& path);
        void OnImGuiRender();

    private:
        void DrawSidePanel(Conqueror::Material* material);
        void DrawPreview(Conqueror::Material* material);
        void DrawProperties(Conqueror::Material* material);
        void DrawCode(Conqueror::Material* material);
        void DrawNodeSearch(Conqueror::Material* material);
        void Recompile(Conqueror::Material* material);
        uint64_t HashGraph(const Conqueror::Material* material) const;

        ::ImNodesContext* m_NodesContext = nullptr;
        // Preview
        std::shared_ptr<Conqueror::Framebuffer> m_PreviewFramebuffer;
        PostProcessStack m_PreviewPost;
        int m_PreviewMesh = 0;          // 0 sphere, 1 cube, 2 plane, 3 cylinder
        float m_PreviewYaw = 0.6f, m_PreviewPitch = 0.35f, m_PreviewDistance = 4.2f;
        const Conqueror::Material* m_LastMaterial = nullptr;
        bool m_PreviewRotate = true;
        float m_PreviewTime = 0.0f;
        // Compilation
        bool m_AutoCompile = true;
        uint64_t m_LastGraphHash = 0;
        float m_DirtyTimer = -1.0f;
        float m_LastCompileMs = 0.0f;
        std::string m_CompileStatus;
        // Code view
        int m_CodeStage = 1;
        int m_CodeView = 0;             // 0 graph source, 1 GLSL (from SPIR-V), 2 SPIR-V, 3 HLSL, 4 MSL
        std::string m_CodeCache;
        uint64_t m_CodeCacheKey = 0;
        int m_SideTab = 0;
        float m_SideWidth = 360.0f;
        char m_SearchBuffer[64] = {};
        ImVec2 m_SearchSpawnPos{ 0, 0 };
        ImVec2 m_GraphOrigin{ 0, 0 };
        class Scene* m_Context = nullptr;
        Entity m_SelectedEntity;
        int m_SelectedMaterialIndex = 0;
        std::string m_MaterialAssetPath;
        std::vector<int> m_PalettePending;
        bool m_HadMaterial = false;
        ImVec2 m_GraphRectMin{ 0, 0 }, m_GraphRectMax{ 0, 0 };   // the add node menu only in this area
        std::shared_ptr<Conqueror::Material> m_AssetMaterial;
    };
}
