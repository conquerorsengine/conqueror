#pragma once

// Engine version (Launcher, About window, project files, release packages: Tools/Release/package.py and make_manifest.py read it here).
// Must match project(... VERSION) in the root CMakeLists.txt: configuration stops if it differs
#define CQ_ENGINE_VERSION "0.579.3"
#define CQ_ENGINE_VERSION_MAJOR 0
#define CQ_ENGINE_VERSION_MINOR 579
#define CQ_ENGINE_VERSION_PATCH 3

namespace Conqueror
{
    inline constexpr const char* EngineVersion = CQ_ENGINE_VERSION;
}
