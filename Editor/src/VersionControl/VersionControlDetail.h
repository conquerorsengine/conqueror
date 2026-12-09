#pragma once

#include "Core/Project/Project.h"

#include <string>

// Version control internal helpers (shared by VersionControl.cpp and VersionControlOps.cpp): running a shell command, quoting, the
// p4 command prefix, a temporary file. Not used outside the editor.
namespace Conqueror::Editor::VersionControl::Detail
{
    // A single argument for the shell (POSIX: single quotes, Windows: double quotes)
    std::string Quote(const std::string& s);
    // Runs the command in the dir folder: stdin empty (/dev/null: git / p4 do not wait to ask for a password),
    // GIT_TERMINAL_PROMPT=0; stdout + stderr together into output. The exit code (-1: could not start)
    int Run(const std::string& dir, const std::string& command, std::string& output);
    // Like Run; stderr separate (commands whose output is parsed: git log, p4 -ztag ...)
    int RunSplit(const std::string& dir, const std::string& command, std::string& out, std::string& err);
    // p4 [-p server] [-u user] [-c workspace] (a project-relative p4 path is resolved against the
    // project)
    std::string P4Command(const VersionControlSettings& s, const std::string& projectDir);
    // Temporary file (path + contents); deleted when the object goes away
    struct TempFile
    {
        std::string Path;
        explicit TempFile(const std::string& content);
        ~TempFile();
        TempFile(const TempFile&) = delete;
        TempFile& operator=(const TempFile&) = delete;
    };
    std::string Trim(std::string s);
}
