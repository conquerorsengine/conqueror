#pragma once

#include "Scene/Scene.h"
#include <filesystem>

namespace Conqueror
{
    class CQ_API SceneSerializer
    {
    public:
        SceneSerializer(const std::shared_ptr<Scene>& scene);

        void Serialize(const std::filesystem::path& filepath);
        void SerializeRuntime(const std::filesystem::path& filepath);

        bool Deserialize(const std::filesystem::path& filepath);
        bool DeserializeRuntime(const std::filesystem::path& filepath);
        
        // Stream-based serialization (for copying a scene)
        void SerializeToStream(std::ostream& stream);
        bool DeserializeFromStream(std::istream& stream);
        
        void SetEditorCamera(class EditorCamera* camera) { m_EditorCamera = camera; }

        // Portable asset paths: project-relative or "CQ:Resources/..." (engine resources)
        static std::string ToAssetPath(const std::string& absolutePath);
        // A single entity's YAML text (change detection: undo, the dirty mark)
        static std::string SerializeEntityToString(Entity entity);
        // 394: asset path references. Replaces the project-relative oldRel path (a file or a "folder/" prefix; bounded by a
        // quote, space, ':' or line break) in text with newRel; changed is false if nothing changed
        static std::string ReplaceAssetPath(const std::string& text, const std::string& oldRel, const std::string& newRel, bool* changed = nullptr);
        // Applies an object's YAML text (the SerializeEntityToString format) in place to the same object: the components are
        // rebuilt from the text, the ID, name, hierarchy and scene order are kept (like an undo snapshot)
        static bool DeserializeEntityInto(const std::string& entityYaml, Entity target);
        // Makes the path newRel in every object in the scene referring to oldRel (an asset moved / renamed in the editor); the number of
        // objects changed
        static int RewriteAssetReferences(Scene& scene, const std::string& oldRel, const std::string& newRel);
        static std::string ResolveAssetPath(const std::string& path);
        // Lighting Settings asset (.cqlighting): the scene's bake settings in a separate file
        static bool SaveLightingSettings(const std::string& path, const struct LightBakeSettings& settings);
        static bool LoadLightingSettings(const std::string& path, struct LightBakeSettings& settings);
        static std::string LightingSettingsToString(const struct LightBakeSettings& settings);
        class EditorCamera* GetEditorCamera() const { return m_EditorCamera; }

    private:
        bool DeserializeFromStreamImpl(std::istream& stream);

        std::shared_ptr<Scene> m_Scene;
        class EditorCamera* m_EditorCamera = nullptr;
    };
}
