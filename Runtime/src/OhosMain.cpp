// HarmonyOS entry point (player): the NAPI module "conqueror" is registered when libconqueror.so loads (ArkTS: import engine from
// 'libconqueror.so', XComponent libraryname: 'conqueror'). The game files in the HAP are extracted to filesDir/game on first start,
// the working directory is set there and the desktop player (CQ_RuntimeMain) runs on the engine thread.
#if defined(__OHOS__)

#include "Platform/OHOS/OHOSPlatform.h"

#include <string>
#include <vector>

int CQ_RuntimeMain(int argc, char** argv);

namespace
{
    // Without a project folder, the game folder itself (the working directory, the .cqproj is there)
    int PlayerEntry(int argc, char** argv)
    {
        std::vector<char*> args(argv, argv + argc);
        std::string project = Conqueror::OHOS::ContentDirectory();
        if (argc < 2 && !project.empty())
            args.push_back(project.data());
        const int count = (int)args.size();
        args.push_back(nullptr);
        return CQ_RuntimeMain(count, args.data());
    }
}

extern "C" __attribute__((constructor)) void CQ_RegisterPlayerModule(void)
{
    Conqueror::OHOS::RegisterModule("conqueror", &PlayerEntry, "game");
}

#endif
