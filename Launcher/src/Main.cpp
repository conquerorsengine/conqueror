#include "Core/Base/ParentConsole.h"
#include "LauncherApp.h"
#include "LauncherLayer.h"

#include "Core/Base/Base.h"
#include "Core/Application.h"
#include "Core/Logging/Log.h"

#include "Core/Utils/FileSystem.h"

#include <filesystem>
#include <cstdlib>
#include <string>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <csignal>
#include <sys/wait.h>
#endif
#include "Core/Base/NativeDialog.h"
#include "Core/Logging/Log.h"

#include <chrono>
#include <fstream>
#include <iterator>
#include <nfd.h>

namespace Conqueror::Launcher
{
    LauncherApp::LauncherApp(const ApplicationSpecification& spec)
        : Application(spec)
    {
        // Window / taskbar icon (X11, Windows; on Wayland the application id + .desktop file)
        GetWindow().SetIcon(FileSystem::ResolveResourcePath("Resources/Logo/AppIcon/conqueror_256.png"));
        // 375: the system file dialog (NFD) was never initialised (it was opened without initialising GTK) and the window's events were
        // not processed while it was open: after "Open Project..." GNOME reported "Not Responding". The dialog now opens while the
        // window's events keep being processed (NativeDialog::Pump)
        {
            const auto t0 = std::chrono::steady_clock::now();
            if (NFD_Init() == NFD_OKAY)
                NFD_SetEventPump(&NativeDialog::Pump, nullptr);
            else
                CQ_CORE_WARN("File dialogs unavailable: {0}", NFD_GetError() ? NFD_GetError() : "NFD_Init failed");
            CQ_CORE_INFO("File dialog backend ready in {0} ms",
                         std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count());
        }
        PushLayer(new LauncherLayer());
    }

    LauncherApp::~LauncherApp()
    {
        NFD_SetEventPump(nullptr, nullptr);
        NFD_Quit();
    }
}

#if defined(_WIN32)
namespace Conqueror::Launcher
{
    // Windows: the editor is started right when the project is chosen, not after the Launcher's window, graphics device and audio are torn down (that
    // took 2-5 s on a slow laptop, the card stayed on screen for that long). Not std::system: it runs "cmd.exe /c <line>", and cmd strips the first
    // and the last quote of a line that starts with a quote and has more than two, and it opens a console window. The Launcher does not wait for it.
    // The editor process the Launcher started and the command line, kept so the Launcher can watch the editor's start-up (SuperviseEditorStart)
    static HANDLE s_EditorProcess = nullptr;
    static std::wstring s_EditorLine;
    static std::chrono::steady_clock::time_point s_EditorStarted;

    void LaunchEditorNow(const std::string& launchCmd)
    {
        CQ_CORE_INFO("Launching engine: {0}", launchCmd);
        Conqueror::Log::FlushAll();   // the engine may take long to start: have the earlier lines in the file
        // The Launcher's own automation script (tests) must not run again in the editor it starts
        SetEnvironmentVariableW(L"CQ_AUTOMATION", nullptr);
        const int n = MultiByteToWideChar(CP_UTF8, 0, launchCmd.c_str(), -1, nullptr, 0);
        std::wstring line(n > 0 ? (size_t)n : 1, L'\0');
        if (n > 0)
            MultiByteToWideChar(CP_UTF8, 0, launchCmd.c_str(), -1, line.data(), n);
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
        {
            // The Launcher has the foreground right (the user just clicked in it): the editor may take the foreground when its window appears. Without
            // it Windows can leave the editor window behind another program's window and the closed card looks like an editor that never opened
            AllowSetForegroundWindow(pi.dwProcessId);
            CloseHandle(pi.hThread);
            // Kept for SuperviseEditorStart (waits on it until the editor's first frame) when it is this Launcher's own editor; another installed version may not write
            // the start-up trace
            bool own = false;
            if (launchCmd.size() > 2 && launchCmd[0] == '"')
            {
                const size_t end = launchCmd.find('"', 1);
                std::error_code ec;
                if (end != std::string::npos)
                    own = std::filesystem::equivalent(std::filesystem::path(launchCmd.substr(1, end - 1)).parent_path(), std::filesystem::current_path(), ec) && !ec;
            }
            if (own)
            {
                s_EditorProcess = pi.hProcess;
                s_EditorLine = line;
                s_EditorStarted = std::chrono::steady_clock::now();
            }
            else
                CloseHandle(pi.hProcess);
            // The Launcher's own shut-down (graphics device, audio, files) runs on in the background at the lowest priority: it must not take the processor
            // from the editor that is starting (two cores on a laptop; the shut-down took seconds)
            SetPriorityClass(GetCurrentProcess(), IDLE_PRIORITY_CLASS);
        }
        else
            CQ_CORE_ERROR("Could not start the editor (error {0}): {1}", (unsigned)GetLastError(), launchCmd);
    }

    namespace
    {
        // True when the editor's start-up trace (written at once, stage by stage) has reached its first frame since 'since'
        bool EditorReachedFirstFrame(const std::filesystem::path& trace, std::filesystem::file_time_type since)
        {
            std::error_code ec;
            if (!std::filesystem::exists(trace, ec) || std::filesystem::last_write_time(trace, ec) < since)
                return false;
            std::ifstream in(trace);
            const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            return text.find("  DONE") != std::string::npos;
        }

        std::string LastTraceStage(const std::filesystem::path& trace)
        {
            std::ifstream in(trace);
            std::string line, last;
            while (std::getline(in, line))
                if (!line.empty() && line != "\r" && line.find("  EXIT") == std::string::npos)
                    last = line;
            return last.empty() ? std::string("(no trace)") : last;
        }
    }

    // Liste 4: on some starts the loading card closed and the editor never opened (the editor process died in the middle of its start; the Launcher had
    // already gone). The Launcher now stays (no window, lowest priority) until the editor's first frame is shown: when the editor process ends before it
    // with an error code, the start is tried once more and the log says why. A normal exit (code 0) or a user closing is never started again.
    void SuperviseEditorStart()
    {
        if (!s_EditorProcess)
            return;
        const char* local = std::getenv("LOCALAPPDATA");
        const std::filesystem::path trace = local ? std::filesystem::path(local) / "ConquerorsEngine" / "Logs" / "ConquerorStartup.log" : std::filesystem::path();
        for (int attempt = 0; attempt < 2; ++attempt)
        {
            const auto launchedAt = std::filesystem::file_time_type::clock::now() - std::chrono::seconds(2);
            bool exited = false;
            DWORD code = 0;
            for (;;)
            {
                if (WaitForSingleObject(s_EditorProcess, 250) == WAIT_OBJECT_0)
                {
                    exited = true;
                    GetExitCodeProcess(s_EditorProcess, &code);
                    break;
                }
                if (!trace.empty() && EditorReachedFirstFrame(trace, launchedAt))
                {
                    CQ_CORE_INFO("The editor showed its first frame; the Launcher is done.");
                    CloseHandle(s_EditorProcess);
                    s_EditorProcess = nullptr;
                    return;
                }
                if (std::chrono::steady_clock::now() - s_EditorStarted > std::chrono::seconds(240))
                {
                    CQ_CORE_WARN("The editor has not shown its first frame after 240 s; the Launcher stops watching.");
                    CloseHandle(s_EditorProcess);
                    s_EditorProcess = nullptr;
                    return;
                }
            }
            CloseHandle(s_EditorProcess);
            s_EditorProcess = nullptr;
            if (!trace.empty() && EditorReachedFirstFrame(trace, launchedAt))
                return;   // it ended after its first frame: the user closed it
            CQ_CORE_ERROR("The editor process ended during its start-up with exit code 0x{0:X} (last stage: {1})", (unsigned)code, trace.empty() ? std::string("?") : LastTraceStage(trace));
            if (local)
                CQ_CORE_ERROR("Its crash report, if it wrote one: {0}", (std::filesystem::path(local) / "ConquerorsEngine" / "crash_dumps").string());
            Conqueror::Log::FlushAll();
            if (code == 0 || attempt == 1)
                return;
            CQ_CORE_WARN("Starting the editor once more.");
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            std::wstring line = s_EditorLine;
            if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
            {
                CQ_CORE_ERROR("Could not start the editor again (error {0})", (unsigned)GetLastError());
                return;
            }
            AllowSetForegroundWindow(pi.dwProcessId);
            CloseHandle(pi.hThread);
            s_EditorProcess = pi.hProcess;
            s_EditorStarted = std::chrono::steady_clock::now();
        }
    }
}
#endif

Conqueror::Application* Conqueror::CreateApplication(ApplicationCommandLineArgs args)
{
    ApplicationSpecification spec;
    spec.Name = "Conqueror's Launcher";   // 395: window title
    spec.CommandLineArgs = args;
    spec.WorkingDirectory = "";
    spec.Width = 1280;
    spec.Height = 720;
    spec.UseAudio = false;   // the Launcher plays no sound; the audio device start-up took 1.7 s of its opening on a slow laptop
    // The window opens when its first frame is drawn (LauncherLayer::OnImGuiRender): until then it was an empty white window on Windows (0.59.3)
    spec.StartHidden = std::getenv("CQ_AUTOMATION") == nullptr || std::getenv("CQ_REAL_START") != nullptr;   // (a test run keeps it visible from the first frame: the hub scripts need the first frames drawn)

    return new Conqueror::Launcher::LauncherApp(spec);
}

int main(int argc, char** argv)
{
    Conqueror::AttachParentConsole();
    // Set the working directory to the executable's folder
    std::filesystem::path exePath = argv[0];
    std::filesystem::path exeDir = exePath.parent_path();
    
    if (!exeDir.empty())
    {
        std::filesystem::current_path(exeDir);
    }
#ifdef __APPLE__
    // Conqueror's Engine.app: the Launcher itself is in Contents/MacOS, the engine's files (bin/, lib/, Tools/) are resources of the bundle
    if (std::error_code ec; std::filesystem::is_directory("../Resources/engine/bin", ec))
        std::filesystem::current_path("../Resources/engine/bin", ec);
#endif

    // Its own log file: the editor the Launcher starts opens Conqueror.log while the Launcher still holds it; on Windows the open file cannot be
    // renamed, so the rotation lost Conqueror.1.log and cut the Launcher's log (the editor's start-up lines were gone from the user's logs)
    Conqueror::LogConfig launcherLog;
    launcherLog.DefaultLogPath = "ConquerorLauncher.log";
    Conqueror::Log::Init(launcherLog);

    CQ_CORE_INFO("Conqueror's Launcher starting...");
    CQ_CORE_INFO("Working Directory: {0}", std::filesystem::current_path().string());

    auto app = Conqueror::CreateApplication({ argc, argv });
    app->Run();
    delete app;

    // Not Windows: the editor is started after the Launcher has shut down (Windows: LaunchEditorNow, called the moment the project is chosen)
    const auto& launchCmd = Conqueror::Launcher::GetPendingLaunchCommand();
    if (!launchCmd.empty())
    {
        CQ_CORE_INFO("Launching engine: {0}", launchCmd);
        Conqueror::Log::FlushAll();
#if !defined(_WIN32)
        unsetenv("CQ_AUTOMATION");   // The Launcher's own automation script (tests) must not run again in the editor it starts
        // The shell waits for the editor, so its result is also the editor's own: only "not found" (127, also a missing library), "not allowed"
        // (126) and a shell that did not start mean that the editor could not be started. Closing it with Ctrl+C said the same before
        const int result = std::system(launchCmd.c_str());
        const int code = result == -1 ? -1 : WIFSIGNALED(result) ? 128 + WTERMSIG(result) : WEXITSTATUS(result);
        if (code == -1 || code == 126 || code == 127)
            CQ_CORE_ERROR("The editor could not be started: {0}", launchCmd);
        else if (code == 128 + SIGINT || code == 128 + SIGTERM || code == 128 + SIGHUP)
            CQ_CORE_INFO("The editor was closed from outside ({0}).", code == 128 + SIGINT ? "Ctrl+C" : code == 128 + SIGTERM ? "SIGTERM" : "the terminal was closed");
        else if (code > 128)
            CQ_CORE_ERROR("The editor stopped unexpectedly (signal {0}); its log is Conqueror.log.", code - 128);
        else if (code != 0)
            CQ_CORE_WARN("The editor ended with the exit code {0}; its log is Conqueror.log.", code);
#endif
    }

#if defined(_WIN32)
    Conqueror::Launcher::SuperviseEditorStart();
#endif
    Conqueror::Log::Shutdown();
    return 0;
}
