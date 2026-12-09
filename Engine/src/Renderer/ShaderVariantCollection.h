#pragma once

#include "Core/Base/Base.h"

#include <string>
#include <vector>

namespace Conqueror
{
    // Shader Variant Collection (Unity): shaders to compile in advance while the game opens (materials, code
    // shaders, Image Effect / Compute shaders). Prevents the compile hitch on first use. The collections in Project
    // Settings > Graphics > Preloaded Shaders are warmed up at game start; a "Warm Up" button in the Inspector.
    namespace ShaderVariantCollections
    {
        constexpr const char* Extension = ".cqshadervariants";
        CQ_API bool Load(const std::string& path, std::vector<std::string>& entries);
        CQ_API bool Save(const std::string& path, const std::vector<std::string>& entries);
        // Compile everything in the collection; the number compiled (errors: those that failed)
        CQ_API int WarmUp(const std::string& path, std::vector<std::string>* errors = nullptr);
        // Project Settings > Graphics > Preloaded Shaders (once; later calls do nothing)
        CQ_API int WarmUpPreloaded();
        CQ_API void ResetPreloaded();
    }
}
