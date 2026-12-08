#pragma once

#include "Core/Base/Base.h"

#include <filesystem>
#include <functional>
#include <string>

// Streaming tar extractor (47: the editor versions and modules the Hub downloads): .tar, .tar.gz / .tgz, .tar.zst. Large archives
// are not loaded into memory; execute permissions and (on POSIX) symbolic links are kept; paths leaving the target folder are
// rejected. GNU long name ('L' / 'K') and pax ('x') headers are supported
namespace Conqueror::TarExtract
{
    // progress: 0..1 (the share of the compressed file's bytes read)
    CQ_API bool Extract(const std::filesystem::path& archive, const std::filesystem::path& destination, std::string& error,
                        const std::function<void(float)>& progress = {});
}
