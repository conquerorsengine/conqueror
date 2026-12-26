// The command line of NativeRuntime.cpp's C++ and C toolchains through ShellCompat.cpp, with the old and the new way to write the /Fo folder
#include "ShellCompat.h"
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
namespace fs = std::filesystem;
static bool utf8 = false;
static std::string Text(const fs::path& p) { if (!utf8) return p.string(); const auto u = p.u8string(); return std::string(u.begin(), u.end()); }
static std::string Quote(const fs::path& p) { return "\"" + Text(p) + "\""; }
static std::string QuoteFolder(const fs::path& p) { return "\"" + Text(p) + "\\\\\""; }
static int Run(const std::string& cmd, std::string& out)
{
    FILE* f = Conqueror::PopenHidden((cmd + " 2>&1").c_str());
    if (!f) return -1;
    char b[4096]; out.clear();
    while (std::fgets(b, sizeof b, f)) out += b;
    return Conqueror::PcloseHidden(f);
}
int main(int argc, char** argv)
{
    const fs::path root = fs::current_path();
    int bad = 0;
    for (const wchar_t* folder : { L"plain", L"with space", L"M\u00fc\u00e7\u00f6" })
        for (const char* cc : { "clang-cl", "cl" })
            for (int c = 0; c < 2; ++c)
                for (int fixed = 0; fixed < 3; ++fixed)
                    for (int debug = 0; debug < 2; ++debug)
                    {
                        const fs::path out = root / "t" / folder / (std::string(cc) + (c ? "c" : "cpp") + std::to_string(fixed) + (debug ? "d" : "r"));
                        std::error_code ec; fs::create_directories(out, ec);
                        const fs::path lib = out / "CQScripts_1.dll";
                        std::string cmd, log; utf8 = fixed == 2;
                        const std::string fo = fixed ? QuoteFolder(out) : Quote(out / ""), opt = debug ? "/Od /Z7" : "/O2";
                        if (!c)
                        {
                            for (const char* f : { "__cq_data_assets.cpp", "__cq_plugin_main.cpp", "NativeBridge.g.h" }) fs::copy_file(root / "gen" / f, out / f, fs::copy_options::overwrite_existing, ec);
                            cmd = std::string(cc) + " /nologo /std:c++20 " + opt + " /EHsc /LD /MD /I" + Quote(root / "cppinc") + " /I" + Quote(out) + " /Fo" + fo + " /Fe" + Quote(lib) + " " +
                                  Quote(out / "__cq_plugin_main.cpp") + " " + Quote(out / "__cq_data_assets.cpp") + " /Tp" + Quote(root / "OptProbe.cpp");
                        }
                        else
                            cmd = std::string(cc) + " /nologo /std:clatest /Zc:preprocessor " + opt + " /LD /MD /I" + Quote(root / "cinc") + " /I" + Quote(out) + " /Fo" + fo + " /Fe" + Quote(lib) + " /Tc" + Quote(root / "one.c");
                        if (debug) cmd += " /link /DEBUG:FULL";
                        const int code = Run(cmd, log);
                        const bool ok = code == 0 && fs::exists(lib, ec);
                        std::printf("%s %-10ls %-8s %-3s %s %s code %d\n", ok ? "OK  " : "FAIL", folder, cc, c ? "C" : "C++", fixed == 2 ? "new+utf8" : fixed ? "new     " : "old     ", debug ? "debug" : "release", code);
                        if (!ok) { std::printf("     %s\n", log.substr(0, 500).c_str()); bad += fixed == 2; }
                    }
    std::printf("%d of the new commands failed\n", bad);
    return bad ? 1 : 0;
}
