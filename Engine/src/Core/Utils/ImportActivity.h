#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>
#include <vector>

// Import Activity (Unity's "Import Activity" window): a record of the assets loaded / reloaded from disk - which
// importer, how long it took, the result. In the editor Window > Import Activity and the Content Browser's
// right-click menu.
namespace Conqueror::ImportActivity
{
    struct Record
    {
        std::string Path;
        std::string Importer;   // "Texture", "Model", "Material", "Audio"
        std::string Info;       // "2048x2048", "12 meshes, 4 materials"
        double Milliseconds = 0.0;
        double Time = 0.0;      // time of the record (seconds since the application started)
        bool Reimport = false;
        bool Ok = true;
    };

    CQ_API void Add(const std::string& path, const std::string& importer, double milliseconds, bool ok, const std::string& info = std::string(),
                    bool reimport = false);
    CQ_API const std::vector<Record>& Records();
    CQ_API void Clear();
    // Increases with every addition (so the window refreshes)
    CQ_API uint64_t Version();
}
