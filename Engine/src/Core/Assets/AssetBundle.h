#pragma once

#include "Core/Base/Base.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace Conqueror::AssetBundles
{
    // Unity AssetBundle: assets (and their dependencies) are packed into a separate archive (.cqbundle); opened while the game runs with
    // LoadAssetBundle (downloadable content, patches, DLC). Archive: the "CQAB" header, a file table (project-relative path, size,
    // compressed size, CRC32), then a zstd block per file. An opened archive is extracted into a cache folder (like Unity's bundle cache;
    // an archive with the same CRC is not extracted again) and that folder is added to the asset search roots: the scene, prefab, texture,
    // sound ... loaders find "Assets/..." paths there too. The portable game package (.cqspace, Core/Project/GamePackage.h) uses the same
    // container format.
    constexpr const char* Extension = ".cqbundle";

    struct FileEntry
    {
        std::string Path;           // project-relative ("Assets/Textures/a.png")
        uint64_t Size = 0;
        uint64_t CompressedSize = 0;
        uint32_t Crc = 0;
    };

    // files: (the project-relative path in the archive, the full path of the source file)
    CQ_API bool Write(const std::string& bundleFile, const std::vector<std::pair<std::string, std::string>>& files, std::string* error = nullptr);
    CQ_API bool ReadTable(const std::string& bundleFile, std::vector<FileEntry>& entries, std::string* error = nullptr);
    // CRC32 (the whole archive file; verification with a manifest)
    CQ_API uint32_t FileCrc(const std::string& path);

    // Progress callback (done, total); the operation is cancelled if it returns false
    using Progress = std::function<bool(size_t done, size_t total)>;
    struct WriteEntry
    {
        std::string Path;           // the project-relative path in the archive
        std::string Source;         // the full path of the source file; Data is written if empty
        std::string Data;
        // If given, the contents are produced at write time (with the table info of the earlier entries: e.g. a manifest with
        // content hashes as the last entry)
        std::function<std::string(const std::vector<FileEntry>& previous)> Generate;
    };
    // Streaming write: the files are compressed one by one (only the current file in memory), the table is written in place at the end. written: the entries'
    // table info (size, CRC) — optional
    CQ_API bool WriteEntries(const std::string& bundleFile, const std::vector<WriteEntry>& entries, std::string* error = nullptr,
                             const Progress& progress = {}, std::vector<FileEntry>* written = nullptr);
    // Reads a single entry (without opening the others; the size and CRC are verified)
    CQ_API bool ReadEntry(const std::string& bundleFile, const std::string& path, std::string& data, std::string* error = nullptr);
    // Extracts all entries into a folder (path safety + size + CRC verification)
    CQ_API bool Extract(const std::string& bundleFile, const std::string& directory, std::string* error = nullptr,
                        const Progress& progress = {});

    // Opens and mounts; a handle (> 0) or 0. If the same archive is opened a second time the same
    // handle is returned
    CQ_API int Load(const std::string& bundleFile, std::string* error = nullptr);
    CQ_API bool Unload(int handle);
    CQ_API void UnloadAll();
    CQ_API bool Contains(int handle, const std::string& assetPath);
    CQ_API std::vector<std::string> GetAssetNames(int handle);
    CQ_API std::vector<std::string> GetLoadedBundles();   // the names of the open archives
    // A project-relative path in the open archives: the full path of the extracted file, empty if
    // none
    CQ_API std::string ResolveMounted(const std::string& relativePath);
}
