#pragma once

#include "Core/Base/Base.h"
#include <functional>
#include <string>
#include <vector>

namespace Conqueror
{
    // A child process without a shell: the arguments pass as they are (no shell expansion / injection), data is written to
    // standard input, standard output is read piece by piece, standard error is discarded. For curl (WebClient) and the AI
    // extensions' command line tools
    class CQ_API ChildProcess
    {
    public:
        // argv[0] is searched in PATH. False if it cannot start (started = false); the exit code is
        // written to exitCode
        static bool Run(const std::vector<std::string>& argv, const std::string& stdinData, const std::string& workingDirectory,
                        const std::function<void(const char* data, size_t size)>& onStdout, int* exitCode = nullptr);
    };
}
