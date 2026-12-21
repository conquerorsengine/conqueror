#pragma once

// Start-up trace (Windows): every stage of the editor's start is appended to <LocalAppData>\ConquerorsEngine\Logs\ConquerorStartup.log at once
// (open, write, close: the line is with the operating system when the process dies, unlike the asynchronous main log whose last lines are lost on a
// hard crash). The next start reads the previous trace: when it never reached "DONE" (the editor's first frame) the main log gets a warning that
// names the last stage and tells whether the process called exit() ("EXIT") or was killed / crashed (no "EXIT"). The finished previous trace is kept
// as ConquerorStartup.prev.log. Other platforms: no-ops.

#include <string>

#if defined(_WIN32)
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <vector>
#endif

namespace Conqueror::StartupTrace
{
#if defined(_WIN32)
    namespace Detail
    {
        inline std::filesystem::path Dir()
        {
            const char* local = std::getenv("LOCALAPPDATA");
            if (!local || !*local)
                return {};
            return std::filesystem::path(local) / "ConquerorsEngine" / "Logs";
        }
        inline std::filesystem::path File() { const auto d = Dir(); return d.empty() ? d : d / "ConquerorStartup.log"; }
        inline std::filesystem::path PrevFile() { const auto d = Dir(); return d.empty() ? d : d / "ConquerorStartup.prev.log"; }
        inline std::string& Problem() { static std::string s; return s; }
        inline std::chrono::steady_clock::time_point& Start() { static auto t = std::chrono::steady_clock::now(); return t; }
        inline bool& Active() { static bool a = false; return a; }
        inline std::atomic<bool>& Finished() { static std::atomic<bool> f{ false }; return f; }
    }

    inline void Mark(const std::string& stage)
    {
        if (!Detail::Active())
            return;
        try
        {
            const auto f = Detail::File();
            if (f.empty())
                return;
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Detail::Start()).count();
            if (stage.rfind("DONE", 0) == 0)
                Detail::Finished() = true;
            std::ofstream out(f, std::ios::app);
            char head[32];
            std::snprintf(head, sizeof(head), "%9.1f ms  ", ms);
            out << head << stage << "\n";
            out.flush();
        }
        catch (...) {}
    }

    // At the editor's entry: reads and keeps the previous trace, starts a new one
    inline void Begin()
    {
        try
        {
            const auto f = Detail::File();
            if (f.empty())
                return;
            std::error_code ec;
            std::filesystem::create_directories(f.parent_path(), ec);
            if (std::filesystem::exists(f, ec))
            {
                std::string text;
                {
                    std::ifstream in(f);
                    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
                }
                if (!text.empty() && text.find("  DONE") == std::string::npos)
                {
                    std::vector<std::string> lines;
                    {
                        std::istringstream split(text);
                        for (std::string line; std::getline(split, line);)
                            if (!line.empty() && line != "\r")
                                lines.push_back(line);
                    }
                    const bool exited = !lines.empty() && lines.back().find("  EXIT") != std::string::npos;
                    if (exited)
                        lines.pop_back();
                    const std::string last = lines.empty() ? std::string("(none)") : lines.back();
                    Detail::Problem() = std::string("the previous editor start did not finish (") +
                        (exited ? "the process called exit() during start-up" : "the process was killed or crashed during start-up") +
                        "); last stage: " + last + "; trace: " + Detail::PrevFile().string();
                }
                std::filesystem::copy_file(f, Detail::PrevFile(), std::filesystem::copy_options::overwrite_existing, ec);
                std::filesystem::remove(f, ec);
            }
            Detail::Start();
            Detail::Active() = true;
            Mark("START (editor process)");
            std::atexit([] { Mark("EXIT (process ending)"); });
        }
        catch (...) {}
    }

    // True in the editor process while its start-up has not reached the first frame yet (the editor started a trace and has not marked DONE)
    inline bool StartingUp() { return Detail::Active() && !Detail::Finished(); }

    // While the editor is starting up: writes "<name> N ms" to the trace when the scope took 40 ms or more (what the card waits for)
    struct Stage
    {
        const char* Name;
        std::chrono::steady_clock::time_point Begin;
        bool On;
        explicit Stage(const char* name) : Name(name), Begin(), On(StartingUp()) { if (On) Begin = std::chrono::steady_clock::now(); }
        ~Stage()
        {
            if (!On)
                return;
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - Begin).count();
            if (ms >= 40.0)
                Mark(std::string("  ") + Name + " " + std::to_string((int)ms) + " ms");
        }
        Stage(const Stage&) = delete;
        Stage& operator=(const Stage&) = delete;
    };

    // Non-empty when the previous editor start did not finish
    inline const std::string& PreviousProblem() { return Detail::Problem(); }
#else
    inline void Mark(const std::string&) {}
    inline void Begin() {}
    inline bool StartingUp() { return false; }
    struct Stage { explicit Stage(const char*) {} };
    inline const std::string& PreviousProblem() { static std::string s; return s; }
#endif
}
