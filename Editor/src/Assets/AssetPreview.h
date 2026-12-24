#pragma once

#include <filesystem>
#include <memory>

namespace Conqueror
{
    class Texture2D;
}

namespace Conqueror::Editor::AssetPreview
{
    // Real thumbnails for model and mesh files (Content Browser and the object picker)
    bool CanPreview(const std::filesystem::path& path);
    // nullptr when not ready (one model is prepared per frame, returned in later frames)
    std::shared_ptr<Texture2D> Get(const std::filesystem::path& path);
    // The same with what a folder listing already knows (no file system call): the path as text and the time of the file
    std::shared_ptr<Texture2D> Get(const std::filesystem::path& path, const std::string& key, std::filesystem::file_time_type time);
    bool CanPreviewExtension(const std::string& lowerCaseExtension);
}
