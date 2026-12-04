#pragma once

#include "Core/Base/Base.h"

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace Conqueror::AssetGuid
{
    // 394: kalıcı varlık kimliği (Unity .meta GUID'i, Godot uid gibi). Kimlik varlığın "<dosya>.meta" yan dosyasında "Guid: <32 onaltılık>"
    // satırıdır; dosya .meta ile birlikte taşınınca (editörde, dosya yöneticisinde ya da git mv ile) kimlik onu izler.
    // Sahne dosyaları başvurdukları proje varlıklarını "AssetIds" tablosunda (yol -> kimlik) tutar: açılırken yerinde olmayan
    // bir varlık kimliğiyle bulunur

    // Varlığın kimliği (yoksa boş)
    CQ_API std::string Read(const std::filesystem::path& asset);
    // Varlığın kimliği; yoksa oluşturulup .meta'ya yazılır (.meta yoksa yalnız kimlikle oluşturulur). Yazılamazsa boş
    CQ_API std::string Ensure(const std::filesystem::path& asset);
    // Kopyalanan varlık (ve klasörün içindekiler) yeni kimlik alır (Unity gibi): kopya ile özgün aynı kimliği taşımaz
    CQ_API void Regenerate(const std::filesystem::path& assetOrFolder);
    // Kimliği taşıyan varlığın projedeki yolu (yoksa boş). Proje klasörü taranır (sonuç önbellekte)
    CQ_API std::filesystem::path Find(const std::string& guid, const std::string& preferredName = {});

    // .meta yazanlar (içe aktarma ayarları) kimliği korur: eski metindeki kimlik satırı yeni metnin başına eklenir
    CQ_API std::string KeepGuid(const std::string& metaPath, const std::string& newMetaText);

    // Kimlik oluşturma açık / kapalı (varsayılan açık). Kaydedilmemiş değişiklik denetimi gibi geçici yazımlar kapatır: proje yalnız açılınca
    // (kaydetmeden) varlıkların yanına .meta yazılmaz; tablo var olan kimliklerle kurulur
    CQ_API void SetCreateEnabled(bool enabled);
    CQ_API bool CreateEnabled();
    struct ScopedNoCreate
    {
        bool Previous;
        ScopedNoCreate() : Previous(CreateEnabled()) { SetCreateEnabled(false); }
        ~ScopedNoCreate() { SetCreateEnabled(Previous); }
    };

    // Proje dosyasının metni için kimlik tablosu: metinde geçen ve var olan "Assets/..." yollarının (yol, kimlik) çiftleri, yola göre
    // sıralı (kaydeden "AssetIds" eşlemesi olarak kök eşlemenin sonuna yazar). Proje yoksa boş
    CQ_API std::vector<std::pair<std::string, std::string>> MakeTable(const std::string& yamlText);
    // Kök eşlemesi blok biçimindeki YAML metnine (sahne, prefab, malzeme) kimlik tablosunu ekler (tablo boşsa metin aynen)
    CQ_API std::string WithTable(const std::string& yamlText);
    // Açılan metinde "AssetIds" tablosu varsa yerinde olmayan varlıkları kimlikleriyle bulup metindeki yollarını düzeltir.
    // what: günlük için dosya adı
    CQ_API std::string ResolveMoved(const std::string& yamlText, const std::string& what);
}
