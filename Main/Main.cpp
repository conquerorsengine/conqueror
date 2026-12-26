#include "Core/Base/Base.h"
#include "Core/Application.h"
#include "Core/Logging/Log.h"
#include "Core/Base/ParentConsole.h"

#include <filesystem>

extern Conqueror::Application* Conqueror::CreateApplication(ApplicationCommandLineArgs args);

#if defined(CQ_PLATFORM_OHOS)
// HarmonyOS: the editor is the shared library the HAP loads (libConquerorsEditor.so); the NAPI module calls this body
// on the engine thread (OhosMain.cpp)
int CQ_EditorMain(int argc, char** argv)
#else
int main(int argc, char** argv)
#endif
{
    Conqueror::AttachParentConsole();
    // Set the working directory to where the executable is
    std::filesystem::path exePath = argv[0];
    std::filesystem::path exeDir = exePath.parent_path();
    
    if (!exeDir.empty())
    {
        std::filesystem::current_path(exeDir);
    }

    Conqueror::Log::Init();

    CQ_CORE_INFO("Conqueror Engine Starting...");
    CQ_CORE_INFO("Working Directory: {0}", std::filesystem::current_path().string());

    auto app = Conqueror::CreateApplication({ argc, argv });
    app->Run();
    delete app;
    // Open Project / New Project: the editor reopens itself with the new project (303); on success this does
    // not return
    Conqueror::Application::RunRelaunch();
    // Let the async log's queue be written to the file (otherwise the last lines before shutdown were
    // lost)
    Conqueror::Log::Shutdown();

    return 0;
}
