#pragma once

#include <string_view>

// Engine version (Launcher, About window, project files, release packages: Tools/Release/package.py and make_manifest.py read it here).
// Must match project(... VERSION) in the root CMakeLists.txt: configuration stops if it differs
#define CQ_ENGINE_VERSION "0.59.16"
#define CQ_ENGINE_VERSION_MAJOR 0
#define CQ_ENGINE_VERSION_MINOR 59
#define CQ_ENGINE_VERSION_PATCH 16
#define CQ_VERSION_TEXT_IMPL(major, minor, patch) #major "." #minor "." #patch
#define CQ_VERSION_TEXT(major, minor, patch) CQ_VERSION_TEXT_IMPL(major, minor, patch)

namespace Conqueror
{
    inline constexpr const char* EngineVersion = CQ_ENGINE_VERSION;
    // The numbers stayed at 0.58.0 while the text went on to 0.59.13
    static_assert(std::string_view(CQ_ENGINE_VERSION) == CQ_VERSION_TEXT(CQ_ENGINE_VERSION_MAJOR, CQ_ENGINE_VERSION_MINOR, CQ_ENGINE_VERSION_PATCH),
                  "CQ_ENGINE_VERSION and CQ_ENGINE_VERSION_MAJOR / MINOR / PATCH differ");
}
