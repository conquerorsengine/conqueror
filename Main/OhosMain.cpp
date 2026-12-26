// HarmonyOS entry point (editor): while libConquerorsEditor.so loads, the NAPI module "ConquerorsEditor" is registered (ArkTS:
// import engine from 'libConquerorsEditor.so', XComponent libraryname: 'ConquerorsEditor'). The engine resources in the HAP
// are extracted to filesDir/editor and the editor runs with the desktop's main body (CQ_EditorMain) on the engine thread.
// The HAP app is a single process, there is no launcher (hub): if no project is given (the ArkTS start() argument), on first
// launch the sample 3D project is copied to filesDir/Projects/My Project and opened; other projects are opened from the File
// menu with the system document picker.
#include "Core/Base/Base.h"

#if defined(CQ_PLATFORM_OHOS)

#include "Platform/OHOS/OHOSPlatform.h"

#include <filesystem>
#include <string>
#include <vector>

int CQ_EditorMain(int argc, char** argv);

namespace
{
    std::string DefaultProject()
    {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path target = fs::path(Conqueror::OHOS::FilesDirectory()) / "Projects" / "My Project";
        for (const auto& entry : fs::directory_iterator(target, ec))
            if (entry.path().extension() == ".cqproj")
                return target.string();
        // The working folder is the extracted engine content (Resources/DefaultProjects/3d: the hub's
        // "3D" template)
        const fs::path source = fs::current_path(ec) / "Resources" / "DefaultProjects" / "3d";
        fs::create_directories(target, ec);
        fs::copy(source, target, fs::copy_options::recursive | fs::copy_options::skip_existing, ec);
        return ec ? std::string() : target.string();
    }

    int EditorEntry(int argc, char** argv)
    {
        std::vector<char*> args(argv, argv + argc);
        std::string project;
        if (argc < 2)
        {
            project = DefaultProject();
            if (!project.empty())
                args.push_back(project.data());
        }
        const int count = (int)args.size();
        args.push_back(nullptr);
        return CQ_EditorMain(count, args.data());
    }
}

extern "C" __attribute__((constructor)) void CQ_RegisterEditorModule(void)
{
    Conqueror::OHOS::RegisterModule("ConquerorsEditor", &EditorEntry, "editor");
}

#endif
