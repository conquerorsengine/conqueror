#pragma once

#include <functional>
#include <memory>
#include <string>

namespace Conqueror
{
    class Material;
    struct MeshRendererComponent;
}

namespace Conqueror::Editor::MaterialEditorUI
{
    // The Unity Lit material inspector (Surface Options / Surface Inputs / Advanced): the .cqmat asset, the
    // material selected in the Content Browser and the material section under the Mesh Renderer use the same UI.
    // True when it changes.
    struct Options
    {
        bool Embedded = false;   // The Mesh Renderer's embedded material: no separate metallic / roughness map and no face selection
    };
    bool DrawProperties(Material& material, const Options& options = {});

    // An asset material was edited: written to disk when the edit ends (the mouse is released)
    void MarkDirty(const std::shared_ptr<Material>& material, const std::string& path);
    void FlushPendingSaves(bool force = false);

    // The Mesh Renderer's material slot + the material section (Inspector)
    void DrawMeshRendererMaterials(MeshRendererComponent& component, const std::string& entityName);

    // The .cqmat selected in the Content Browser
    void DrawAssetInspector(const std::string& path);

    // Assign to a Mesh Renderer from a .cqmat file (drag and drop, automation)
    bool AssignMaterial(MeshRendererComponent& component, const std::string& path);

    // "Open Shader Graph": opens the editor panel (bound by EditorLayer)
    void SetOpenGraphCallback(std::function<void(const std::string& materialPath)> callback);
    void OpenGraph(const std::string& materialPath);

    // A generic asset slot (Unity's object field): a file name button, drag and drop from the Content Browser, a
    // picker, clear. path is kept as an absolute path inside the project (written relative when the scene is saved).
    // True when it changes.
    bool AssetPathSlot(const char* label, std::string& path, const char* extension, const char* typeName, const char* tooltip = nullptr);

    // A unique path for a new material file: <Assets>/Materials/<name>.cqmat
    std::string UniqueMaterialPath(const std::string& directory, const std::string& name);
}
