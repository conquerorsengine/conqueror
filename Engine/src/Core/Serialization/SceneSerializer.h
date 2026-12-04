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
        
        // Stream-based serialization (scene kopyalama için)
        void SerializeToStream(std::ostream& stream);
        bool DeserializeFromStream(std::istream& stream);
        
        void SetEditorCamera(class EditorCamera* camera) { m_EditorCamera = camera; }

        // Taşınabilir varlık yolları: proje göreli ya da "CQ:Resources/..." (motor kaynakları)
        static std::string ToAssetPath(const std::string& absolutePath);
        // Tek varlığın YAML metni (değişiklik algılama: geri alma, kirli işareti)
        static std::string SerializeEntityToString(Entity entity);
        // 394: varlık yolu başvuruları. text içinde proje göreli oldRel yolunu (dosya ya da "klasör/" öneki; tırnak, boşluk, ':'
        // ya da satır sonuyla sınırlı) newRel ile değiştirir; değişiklik yoksa changed false
        static std::string ReplaceAssetPath(const std::string& text, const std::string& oldRel, const std::string& newRel, bool* changed = nullptr);
        // Nesnenin YAML metnini (SerializeEntityToString biçimi) aynı nesneye yerinde uygular: bileşenler metinden yeniden kurulur,
        // kimlik, ad, hiyerarşi ve sahne sırası korunur (geri alma anlık görüntüsü gibi)
        static bool DeserializeEntityInto(const std::string& entityYaml, Entity target);
        // Sahnede oldRel'e başvuran her nesnede yolu newRel yapar (editörde taşınan / yeniden adlandırılan varlık); değişen nesne sayısı
        static int RewriteAssetReferences(Scene& scene, const std::string& oldRel, const std::string& newRel);
        static std::string ResolveAssetPath(const std::string& path);
        // Lighting Settings varlığı (.cqlighting): sahnenin pişirme ayarları ayrı dosyada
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
