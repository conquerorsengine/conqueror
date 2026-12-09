#pragma once

#include "Core/Base/Base.h"

#include <string>

namespace Conqueror
{
    // Crash reporter (like Unreal's CrashReporter, in-process):
    //  - Linux/macOS: a handler on an alternate stack for SIGSEGV/SIGABRT/SIGFPE/SIGILL/SIGBUS, backtrace -> report file + stderr
    //  - Windows: an unhandled exception filter -> a report with the module+address stack + a minidump (.dmp, if dbghelp exists)
    // Report: <ReportDirectory>/crash_<time>_<pid>.txt. Not installed in sanitizer builds (so the ASan report is not disturbed).
    class CQ_API CrashHandler
    {
    public:
        // Installed once; appName shows in the report header
        static void Install(const std::string& appName);
        // The report folder (<project>/crash_dumps when a project is open, the user data folder in a built game)
        static void SetReportDirectory(const std::string& directory);
        static std::string GetReportDirectory();
        static bool IsInstalled();
        // Test: crash on purpose ("segv", "abort", "fpe")
        [[noreturn]] static void TriggerTestCrash(const std::string& kind);
    };
}
