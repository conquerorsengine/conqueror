#pragma once

#include "Core/Base/Base.h"

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace Conqueror::AssetGuid
{
    // 394: a persistent asset ID (like a Unity .meta GUID, a Godot uid). The ID is the "Guid: <32 hex>" line in the asset's "<file>.meta"
    // side file; when the file is moved together with the .meta (in the editor, in a file manager or with git mv), the ID follows it. Scene
    // files keep the project assets they refer to in an "AssetIds" table (path -> ID): when opened, an asset that is not in its place is
    // found by its ID

    // The asset's ID (empty if none)
    CQ_API std::string Read(const std::filesystem::path& asset);
    // The asset's ID; if none, it is created and written into the .meta (if there is no .meta, one is created with
    // only the ID). Empty if it cannot be written
    CQ_API std::string Ensure(const std::filesystem::path& asset);
    // A copied asset (and the contents of a folder) gets a new ID (as in Unity): the copy does not carry the same ID
    // as the original
    CQ_API void Regenerate(const std::filesystem::path& assetOrFolder);
    // The project path of the asset carrying the ID (empty if none). The project folder is scanned
    // (the result is cached)
    CQ_API std::filesystem::path Find(const std::string& guid, const std::string& preferredName = {});

    // Writers of .meta (import settings) keep the ID: the ID line from the old text is added to the start of the
    // new text
    CQ_API std::string KeepGuid(const std::string& metaPath, const std::string& newMetaText);

    // ID creation on / off (on by default). Temporary writes like the unsaved-changes check turn it off: merely opening a project (without
    // saving) does not write .meta files next to the assets; the table is built with the existing IDs
    CQ_API void SetCreateEnabled(bool enabled);
    CQ_API bool CreateEnabled();
    struct ScopedNoCreate
    {
        bool Previous;
        ScopedNoCreate() : Previous(CreateEnabled()) { SetCreateEnabled(false); }
        ~ScopedNoCreate() { SetCreateEnabled(Previous); }
    };

    // The ID table for a project file's text: the (path, ID) pairs of the existing "Assets/..." paths that appear in the text, sorted
    // by path (the saver writes it at the end of the root mapping as the "AssetIds" mapping). Empty if there is no project
    CQ_API std::vector<std::pair<std::string, std::string>> MakeTable(const std::string& yamlText);
    // Adds the ID table to YAML text whose root mapping is in block style (scene, prefab, material) (the text as is if the
    // table is empty)
    CQ_API std::string WithTable(const std::string& yamlText);
    // If the opened text has an "AssetIds" table, finds the assets not in their place by their IDs and fixes their paths
    // in the text. what: the file name for the log
    CQ_API std::string ResolveMoved(const std::string& yamlText, const std::string& what);
}
