#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>
#include <vector>

// Package archive (.cqpackage): a gzip-compressed tar (a single file like Unity's .unitypackage; opens with external
// tools too). Entry paths relative to the project root ("Assets/Materials/Brick.cqmat",
// "Packages/my.addon/addon.yaml").
namespace Conqueror::Archive
{
    struct Entry
    {
        std::string Path;
        std::vector<uint8_t> Data;
    };

    CQ_API bool WriteTarGz(const std::string& file, const std::vector<Entry>& entries, std::string* error = nullptr);
    CQ_API bool ReadTarGz(const std::string& file, std::vector<Entry>& out, std::string* error = nullptr);
}
