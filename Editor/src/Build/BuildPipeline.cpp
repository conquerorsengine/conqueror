#include "Renderer/SpriteAtlas.h"
#include "BuildPipeline.h"
#include "Core/Base/ExecutableNames.h"
#include <crnlib.h>
#include <thread>
#include "Build/AssetBundleBuilder.h"
#include <cstring>
#include <set>

#include <IconsFontAwesome6.h>
#include "Core/Base/Version.h"
#include "Core/Project/ProjectSerializer.h"
#include "Core/Project/EditorInstalls.h"
#include "Core/Project/PlatformModules.h"
#include "Core/Project/GamePackage.h"
#include "Scripting/ScriptRuntime.h"
#include "Core/Utils/DynamicLibrary.h"
#include "Scripting/NativeScriptCompiler.h"
#include "Core/Logging/Log.h"
#include "Renderer/RHI/TextureSettings.h"

#include <stb_image.h>
#include <stb_image_resize2.h>
#include "stb_image_write.h"
#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <thread>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace Conqueror::Editor
{
    namespace
    {
        // Derlenmiş oyuna kopyalanan motor kaynakları (çalışma zamanı FileSystem::ResolveResourcePath yukarı doğru arar)
        const char* kEngineResourceDirs[] = { "Resources/Fonts", "Resources/Textures", "Resources/skybox", "Resources/test", "Resources/Packages", "Resources/Scripting",
                                              "Resources/Logo" };   // açılış ekranı logosu, varsayılan uygulama simgesi
        const char* kBuildMarker = "build_info.yaml";

        std::string SanitizeName(const std::string& name)
        {
            std::string out;
            for (char c : name)
            {
                if (std::isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.')
                    out += c;
                else if (c == ' ')
                    out += '_';
            }
            while (!out.empty() && (out.back() == '.' || out.back() == '_'))
                out.pop_back();
            return out.empty() ? "Game" : out;
        }

        // Leave AssetBundle Assets Out: derleme başlarken doldurulur (proje göreli yollar)
        std::set<std::string> s_BundledAssets;
        fs::path s_BundleProjectDir;

        // Ada göre atlanan klasör / dosyalar (paketlenmiş varlık listesine bakmaz: derleme sürerken arayüzden de güvenle çağrılır)
        bool SkipName(const fs::path& p)
        {
            const std::string name = p.filename().string();
            // AssetBundles: Build AssetBundles çıktısı (paketler oyunla ayrı dağıtılır), UserSettings: kullanıcıya özel editör ayarları
            static const char* kSkip[] = { "Library", "Builds", "Screenshots", ".git", ".vs", ".idea", "imgui.ini", "AssetBundles", "UserSettings" };
            for (const char* s : kSkip)
                if (name == s)
                    return true;
            const std::string ext = p.extension().string();
            return ext == ".log" || ext == ".tmp";
        }

        bool SkipEntry(const fs::path& p)
        {
            if (SkipName(p))
                return true;
            const std::string ext = p.extension().string();
            if (!s_BundledAssets.empty())
            {
                std::error_code ec;
                std::string rel = fs::relative(p, s_BundleProjectDir, ec).generic_string();
                for (const char* sidecar : { ".meta", ".cqsprite" })
                    if (rel.size() > std::strlen(sidecar) && rel.compare(rel.size() - std::strlen(sidecar), std::string::npos, sidecar) == 0)
                        rel.resize(rel.size() - std::strlen(sidecar));
                if (!ec && s_BundledAssets.count(rel))
                    return true;
            }
            return ext == ".log" || ext == ".tmp";
        }

        struct CopyStats
        {
            size_t Files = 0;
            uint64_t Bytes = 0;
        };

        // Use Crunch Compression (Texture Import), Unity gibi gerçek Crunch (crnlib): oyun klasöründeki görsel MaxSize'a göre küçültülüp
        // (mip zinciriyle) DXT1 / DXT5 bloklarına kodlanır ve "<görsel>.crn" olarak sıkıştırılır; oyun bu dosyayı doğrudan GPU biçimine
        // çözer. Read/Write kapalıysa (ve sprite değilse: fizik dış hattı pikselleri okur) özgün görsel oyundan çıkarılır
        void CrunchTextures(const fs::path& assets)
        {
            std::error_code ec;
            uint64_t before = 0, after = 0;
            int count = 0, removed = 0;
            for (fs::recursive_directory_iterator it(assets, ec), end; !ec && it != end; it.increment(ec))
            {
                if (it->path().extension() != ".meta")
                    continue;
                fs::path image = it->path();
                image.replace_extension();
                std::error_code fe;
                if (!fs::is_regular_file(image, fe))
                    continue;
                TextureImportSettings settings;
                if (!TextureImportSettings::Load(image.string(), settings))
                    continue;
                settings = settings.ForPlatform(TextureImportSettings::CurrentPlatform());
                if (!settings.UseCrunch || settings.Compression == TextureCompression::None || settings.Shape != TextureShape::Texture2D ||
                    (settings.Type == TextureType::NormalMap && settings.NormalFromGrayscale))
                    continue;
                if (stbi_is_hdr(image.string().c_str()) || stbi_is_16_bit(image.string().c_str()))
                    continue;
                // Motorun dokuları dikey çevrilmiş yüklenir (OpenGL alt-sol köken): .crn de aynı yönde
                stbi_set_flip_vertically_on_load_thread(1);
                int w = 0, h = 0, channels = 0;
                unsigned char* loaded = stbi_load(image.string().c_str(), &w, &h, &channels, 4);
                stbi_set_flip_vertically_on_load_thread(0);
                if (!loaded)
                    continue;
                std::vector<unsigned char> pixels(loaded, loaded + (size_t)w * h * 4);
                stbi_image_free(loaded);
                // MaxSize (en-boy oranı korunur)
                const int maxSize = std::max(32, settings.MaxSize);
                if (std::max(w, h) > maxSize)
                {
                    const float k = (float)maxSize / (float)std::max(w, h);
                    const int tw = std::max(1, (int)std::lround(w * k)), th = std::max(1, (int)std::lround(h * k));
                    std::vector<unsigned char> scaled((size_t)tw * th * 4);
                    stbir_resize(pixels.data(), w, h, 0, scaled.data(), tw, th, 0, STBIR_RGBA,
                                 settings.Type == TextureType::NormalMap ? STBIR_TYPE_UINT8 : STBIR_TYPE_UINT8_SRGB, STBIR_EDGE_CLAMP, STBIR_FILTER_MITCHELL);
                    pixels.swap(scaled);
                    w = tw;
                    h = th;
                }
                bool hasAlpha = false;
                for (size_t i = 0; i < (size_t)w * h && !hasAlpha; ++i)
                    hasAlpha = pixels[i * 4 + 3] != 255;
                crn_comp_params comp;
                comp.m_width = (crn_uint32)w;
                comp.m_height = (crn_uint32)h;
                comp.m_format = hasAlpha ? cCRNFmtDXT5 : cCRNFmtDXT1;
                comp.m_file_type = cCRNFileTypeCRN;
                comp.m_pImages[0][0] = reinterpret_cast<const crn_uint32*>(pixels.data());
                // Compressor Quality 0..100 -> Crunch kalite seviyesi 0..255 (Unity ile aynı ölçek)
                comp.m_quality_level = (crn_uint32)std::clamp(settings.CrunchQuality * 255 / 100, (int)cCRNMinQualityLevel, (int)cCRNMaxQualityLevel);
                comp.m_num_helper_threads = std::min(15u, std::max(1u, std::thread::hardware_concurrency()) - 1u);
                const bool linear = settings.Type == TextureType::NormalMap;
                comp.set_flag(cCRNCompFlagPerceptual, !linear);
                crn_mipmap_params mips;
                mips.m_mode = settings.Mipmaps ? cCRNMipModeGenerateMips : cCRNMipModeNoMips;
                mips.m_gamma_filtering = !linear;
                if (!comp.check())
                    continue;
                crn_uint32 size = 0;
                void* crn = crn_compress(comp, mips, size);
                if (!crn || size == 0)
                {
                    CQ_CORE_WARN("[Build] Crunch failed for {0}", image.string());
                    continue;
                }
                const uint64_t original = (uint64_t)fs::file_size(image, fe);
                {
                    std::ofstream out(image.string() + ".crn", std::ios::binary | std::ios::trunc);
                    out.write((const char*)crn, (std::streamsize)size);
                }
                crn_free_block(crn);
                before += original;
                after += size;
                ++count;
                if (!settings.ReadWrite && settings.Type != TextureType::Sprite)
                {
                    fs::remove(image, fe);
                    ++removed;
                }
            }
            if (count > 0)
                CQ_CORE_INFO("[Build] Crunch: {0} texture(s) encoded ({1} KB images -> {2} KB .crn), {3} original image(s) left out",
                             count, before / 1024, after / 1024, removed);
        }

        bool CopyTree(const fs::path& src, const fs::path& dst, CopyStats& stats, std::string& error, const std::atomic<bool>* cancel)
        {
            std::error_code ec;
            if (!fs::exists(src, ec))
                return true;
            if (fs::is_regular_file(src, ec))
            {
                fs::create_directories(dst.parent_path(), ec);
                fs::copy_file(src, dst, fs::copy_options::overwrite_existing, ec);
                if (ec)
                {
                    error = "Cannot copy " + src.string() + ": " + ec.message();
                    return false;
                }
                ++stats.Files;
                stats.Bytes += (uint64_t)fs::file_size(dst, ec);
                return true;
            }
            fs::create_directories(dst, ec);
            for (auto it = fs::recursive_directory_iterator(src, fs::directory_options::skip_permission_denied, ec);
                 it != fs::recursive_directory_iterator(); it.increment(ec))
            {
                if (ec)
                {
                    error = "Cannot read " + src.string() + ": " + ec.message();
                    return false;
                }
                if (cancel && cancel->load())
                {
                    error = "Cancelled";
                    return false;
                }
                const fs::path& p = it->path();
                if (SkipEntry(p))
                {
                    if (it->is_directory(ec))
                        it.disable_recursion_pending();
                    continue;
                }
                const fs::path target = dst / fs::relative(p, src, ec);
                if (it->is_directory(ec))
                {
                    fs::create_directories(target, ec);
                    continue;
                }
                fs::create_directories(target.parent_path(), ec);
                fs::copy_file(p, target, fs::copy_options::overwrite_existing, ec);
                if (ec)
                {
                    error = "Cannot copy " + p.string() + ": " + ec.message();
                    return false;
                }
                ++stats.Files;
                stats.Bytes += (uint64_t)fs::file_size(target, ec);
            }
            return true;
        }

        // Komutu çalıştırır, çıktısını satır satır günlüğe aktarır
        int RunCommand(const std::string& command, const std::function<void(const std::string&)>& log)
        {
#ifdef _WIN32
            FILE* pipe = _popen((command + " 2>&1").c_str(), "r");
#else
            FILE* pipe = popen(("LC_ALL=C " + command + " 2>&1").c_str(), "r");
#endif
            if (!pipe)
                return -1;
            char line[1024];
            while (std::fgets(line, sizeof(line), pipe))
            {
                std::string s(line);
                while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
                    s.pop_back();
                if (log && !s.empty())
                    log(s);
            }
#ifdef _WIN32
            return _pclose(pipe);
#else
            const int status = pclose(pipe);
            return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
        }

        std::string FormatBytes(uint64_t bytes)
        {
            char buf[64];
            if (bytes >= (1ull << 30)) std::snprintf(buf, sizeof(buf), "%.2f GB", (double)bytes / (double)(1ull << 30));
            else if (bytes >= (1ull << 20)) std::snprintf(buf, sizeof(buf), "%.1f MB", (double)bytes / (double)(1ull << 20));
            else std::snprintf(buf, sizeof(buf), "%.1f KB", (double)bytes / 1024.0);
            return buf;
        }

        // Uzantıdan betik dili (betik çalışma zamanları kurulmamışsa da): yerel diller pakete giremez, diğerleri bildirime yazılır
        struct LanguageInfo { const char* Ext; const char* Id; const char* Name; };
        const LanguageInfo kScriptLanguages[] = {
            { ".cpp", "cpp", "C++" }, { ".cc", "cpp", "C++" }, { ".cxx", "cpp", "C++" }, { ".c", "c", "C" }, { ".rs", "rust", "Rust" },
            { ".zig", "zig", "Zig" }, { ".cqs", "cqs", "ConquerorScript" }, { ".luaq", "luaq", "LuaQ" }, { ".cqgraph", "graph", "Visual Script" },
            { ".cqstategraph", "stategraph", "State Graph" }, { ".py", "py", "Python" }, { ".cs", "cs", "C#" }, { ".java", "java", "Java" },
        };

        const LanguageInfo* ScriptLanguageOf(const fs::path& p)
        {
            std::string ext = p.extension().string();
            for (char& c : ext)
                c = (char)std::tolower((unsigned char)c);
            if (Scripting::ScriptRuntime* rt = Scripting::ScriptRuntimes::ForPath(p.string()))
            {
                // Kayıtlı çalışma zamanı önceliklidir (uzantı listesi değişirse de doğru dil)
                for (const auto& l : kScriptLanguages)
                    if (std::strcmp(l.Id, rt->GetLanguageId()) == 0)
                        return &l;
            }
            for (const auto& l : kScriptLanguages)
                if (ext == l.Ext)
                    return &l;
            return nullptr;
        }

        // Proje içeriği (SkipEntry kurallarıyla, normal derlemenin kopyaladığı dosyalar): (proje göreli yol, tam yol)
        bool CollectFiles(const fs::path& projectDir, const fs::path& sub, const std::set<std::string>& skip,
                          std::vector<std::pair<std::string, std::string>>& out, std::string& error, const std::atomic<bool>* cancel)
        {
            std::error_code ec;
            const fs::path src = projectDir / sub;
            if (!fs::exists(src, ec))
                return true;
            for (auto it = fs::recursive_directory_iterator(src, fs::directory_options::skip_permission_denied, ec);
                 it != fs::recursive_directory_iterator(); it.increment(ec))
            {
                if (ec)
                {
                    error = "Cannot read " + src.string() + ": " + ec.message();
                    return false;
                }
                if (cancel && cancel->load())
                {
                    error = "Cancelled";
                    return false;
                }
                const fs::path& p = it->path();
                if (SkipEntry(p))
                {
                    if (it->is_directory(ec))
                        it.disable_recursion_pending();
                    continue;
                }
                if (!it->is_regular_file(ec))
                    continue;
                const std::string rel = fs::relative(p, projectDir, ec).generic_string();
                if (ec || rel.empty() || rel.rfind("..", 0) == 0 || skip.count(rel))
                    continue;
                out.emplace_back(rel, p.string());
            }
            return true;
        }

        // Taşınabilir oyun paketi (.cqspace): oyuncu ikilisi ve motor kaynakları yok (oyuncu getirir); proje dosyası, Assets/, Packages/
        // ve bildirim tek dosyada. Doku Crunch'ı (DXT blokları: masaüstü GPU biçimi) uygulanmaz; paket zstd ile sıkıştırılır
        BuildReport RunPortableBuild(const BuildOptions& o, const std::function<void(float, const std::string&)>& progress,
                                     const std::function<void(const std::string&)>& log, const std::atomic<bool>* cancel)
        {
            const auto start = std::chrono::steady_clock::now();
            BuildReport report;
            std::error_code ec;
            auto step = [&](float p, const std::string& s) {
                if (progress) progress(p, s);
                if (log) log("== " + s);
            };
            auto warn = [&](const std::string& w) {
                report.Warnings.push_back(w);
                if (log) log("WARNING: " + w);
            };
            auto fail = [&](const std::string& error) {
                report.Success = false;
                report.Error = error;
                if (log) log("ERROR: " + error);
                report.Seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                return report;
            };

            step(0.02f, "Validating project");
            const auto scenes = o.Config.GetBuildScenes();
            if (scenes.empty())
                return fail("No scenes in Build Settings. Add the open scene with \"Add Open Scenes\".");
            for (const auto& s : scenes)
                if (!fs::exists(o.ProjectDir / s, ec))
                    return fail("Scene missing: " + s);
            if (o.OutputDir.empty())
                return fail("No output folder");
            const fs::path outCanon = fs::weakly_canonical(o.OutputDir, ec);
            const fs::path projCanon = fs::weakly_canonical(o.ProjectDir, ec);
            if (outCanon == projCanon || outCanon.string().rfind((projCanon / "Assets").string(), 0) == 0 ||
                outCanon.string().rfind((projCanon / "Packages").string(), 0) == 0)
                return fail("The output folder cannot be the project, its Assets or its Packages folder");

            // Makine koduna derlenen betikler (C++, C, Rust, Zig) her platform için ayrı derlenir: pakete giremez
            step(0.05f, "Checking scripts");
            std::set<std::string> skip;
            const auto blockers = BuildPipeline::FindPortableBlockers(o.ProjectDir);
            if (!blockers.empty())
            {
                std::string list;
                for (const auto& b : blockers)
                    list += "\n  " + b.Path + " (" + b.Language + ")";
                if (!o.Config.Build.PortableSkipNativeScripts)
                    return fail(std::to_string(blockers.size()) + " script(s) compile to native machine code for one platform and cannot run from a "
                                "portable game package:" + list + "\nRemove them or rewrite them in ConquerorScript, LuaQ, Visual Script, Python, C# "
                                "or Java, or turn on \"Skip Native Scripts\" in Build Settings to build the package without them.");
                warn("Skip Native Scripts: " + std::to_string(blockers.size()) + " native script(s) are left out of the package; objects that use "
                     "them run without these scripts:" + list);
                for (const auto& b : blockers)
                    skip.insert(b.Path);
            }
            if (fs::is_directory(o.ProjectDir / "Plugins", ec))
                warn("Plugins/ (native libraries such as steam_api) is not included: portable packages contain no machine code");
            if (cancel && cancel->load())
                return fail("Cancelled");

            // Proje içeriği (Leave AssetBundle Assets Out: paketlere atanmış varlıklar alınmaz)
            step(0.1f, "Collecting Assets and Packages");
            s_BundledAssets.clear();
            s_BundleProjectDir = o.ProjectDir;
            if (o.Config.Build.ExcludeBundledAssets)
                for (const auto& name : AssetBundleBuilder::GetAllBundleNames())
                    for (const auto& f : AssetBundleBuilder::GetAssetsInBundle(name))
                        s_BundledAssets.insert(f);
            std::vector<std::pair<std::string, std::string>> files;
            std::string error;
            const bool collected = CollectFiles(o.ProjectDir, "Assets", skip, files, error, cancel) &&
                                   CollectFiles(o.ProjectDir, "Packages", skip, files, error, cancel);
            if (!s_BundledAssets.empty())
                CQ_CORE_INFO("[Build] {0} asset(s) left out (in AssetBundles)", s_BundledAssets.size());
            s_BundledAssets.clear();
            if (!collected)
                return fail(error);
            std::sort(files.begin(), files.end());

            // Bildirim: betik dilleri ve oyuncunun kurulu yazılım isteyen özellikleri
            std::set<std::string> languages, features;
            std::set<std::string> languageNames;
            for (const auto& [rel, abs] : files)
                if (const LanguageInfo* l = ScriptLanguageOf(abs); l && !GamePackage::IsNativeLanguage(l->Id))
                {
                    languages.insert(l->Id);
                    languageNames.insert(l->Name);
                    if (const std::string f = GamePackage::FeatureForLanguage(l->Id); !f.empty())
                        features.insert(f);
                }
            if (o.Config.XR.InitializeOnStartup && o.Config.XR.OpenXR)
                features.insert("openxr");
            if (features.count("python"))
                warn("The game uses Python scripts: players need Python 3 (the web player cannot run them)");
            if (features.count("dotnet"))
                warn("The game uses C# scripts: players need the .NET SDK installed (the web and mobile players cannot run them)");
            if (features.count("java"))
                warn("The game uses Java scripts: players need a JDK installed (the web and mobile players cannot run them)");
            if (log)
            {
                std::string names;
                for (const auto& n : languageNames)
                    names += (names.empty() ? "" : ", ") + n;
                log("Script languages: " + (names.empty() ? std::string("none") : names));
            }

            // Proje dosyası: başlangıç sahnesi = ilk derleme sahnesi, hedef platform boş (oyuncunun çalıştığı platform)
            const std::string product = SanitizeName(o.Config.Name);
            const std::string projectFile = o.ProjectFile.empty() ? product + ".cqproj" : o.ProjectFile.filename().string();
            std::string projectText;
            {
                auto project = std::make_shared<Project>();
                project->GetConfig() = o.Config;
                project->GetConfig().StartScene = scenes.front();
                project->GetConfig().TargetPlatform.clear();
                projectText = ProjectSerializer(project).SerializeText();
            }
            files.erase(std::remove_if(files.begin(), files.end(), [&](const auto& f) { return f.first == projectFile; }), files.end());

            GamePackage::Manifest manifest;
            manifest.Name = o.Config.Name;
            manifest.Version = o.Config.Version;
            manifest.Company = o.Config.Organization;
            manifest.ProjectFile = projectFile;
            manifest.StartScene = scenes.front();
            manifest.Scenes = scenes;
            manifest.ScriptLanguages.assign(languages.begin(), languages.end());
            manifest.Features.assign(features.begin(), features.end());
            manifest.Development = o.Config.Build.DevelopmentBuild;

            fs::create_directories(o.OutputDir, ec);
            if (ec)
                return fail("Cannot create the output folder: " + ec.message());
            const fs::path package = BuildPipeline::PortablePackagePath(o.OutputDir, o.Config);
            step(0.15f, "Writing " + package.filename().string() + " (" + std::to_string(files.size() + 1) + " files)");
            GamePackage::Manifest written;
            const bool ok = GamePackage::Write(package.string(), manifest, files, { { projectFile, projectText } }, &error,
                                               [&](size_t done, size_t total) {
                                                   if (progress && total > 0)
                                                       progress(0.15f + 0.8f * (float)done / (float)total, "Writing " + package.filename().string());
                                                   return !(cancel && cancel->load());
                                               }, &written);
            if (!ok)
                return fail(error == "Cancelled" ? error : "Cannot write " + package.string() + ": " + error);

            report.Success = true;
            report.Executable = package;
            report.Files = (size_t)written.Files;
            report.Bytes = (uint64_t)fs::file_size(package, ec);
            report.Seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            if (log)
                log("Build succeeded: " + package.string() + " (" + FormatBytes(report.Bytes) + ", " + std::to_string(written.Files) + " files, " +
                    FormatBytes(written.Size) + " unpacked, needs Conqueror Engine " + written.EngineVersion + " or newer) in " +
                    std::to_string((int)(report.Seconds * 1000.0)) + " ms");
            step(1.0f, "Done");
            if (o.RunAfterBuild)
            {
                std::string launchError;
                if (!BuildPipeline::Launch(package, &launchError) && log)
                    log("Could not start the game: " + launchError);
            }
            return report;
        }
    }

    BuildPipeline& BuildPipeline::Get()
    {
        static BuildPipeline s;
        return s;
    }

    BuildPipeline::~BuildPipeline()
    {
        m_Cancel = true;
        if (m_Thread.joinable())
            m_Thread.join();
    }

    std::string BuildPipeline::HostPlatform()
    {
#if defined(_WIN32) && (defined(_M_ARM64) || defined(__aarch64__))
        return "Windows ARM64";
#elif defined(_WIN32)
        return "Windows";
#elif defined(__APPLE__)
        return "macOS";
#elif defined(__OpenBSD__)
        return "OpenBSD";
#elif defined(__NetBSD__)
        return "NetBSD";
#elif defined(__FreeBSD__) || defined(__DragonFly__)
        return "FreeBSD";
#elif defined(__gnu_hurd__) || defined(__GNU__)
        return "GNU Hurd";
#elif defined(__aarch64__)
        return "Linux ARM64";
#elif defined(__arm__)
        return "Linux ARM (32-bit)";
#elif defined(__i386__)
        return "Linux x86 (32-bit)";
#elif defined(__riscv)
        return "Linux RISC-V";
#elif defined(__powerpc64__)
        return "Linux PowerPC";
#elif defined(__loongarch64)
        return "Linux LoongArch";
#else
        return "Linux";
#endif
    }

    const std::vector<BuildPipeline::PlatformInfo>& BuildPipeline::Platforms()
    {
        static const std::vector<PlatformInfo> s_Platforms = {
            { PortablePlatform, ICON_FA_BOX_ARCHIVE, "One file (Builds/<Game>.cqspace) that the Conqueror player opens on Windows, macOS, Linux, "
              "Android and the web, like a .love or .jar file: scenes, assets and scripts in ConquerorScript, LuaQ, Visual Script, State Graph, "
              "Python, C# or Java. Native scripts (C++, C, Rust, Zig) are compiled per platform and cannot be in it. Needs a player of the same "
              "or a newer engine version." },
            { "Windows", ICON_FA_DESKTOP, "Built on Windows (MSVC / MinGW) or cross-built from Linux with MinGW (Tools/Windows)." },
            { "Windows ARM64", ICON_FA_DESKTOP, "Windows on ARM (Snapdragon X laptops, Surface Pro): built on Windows with Visual Studio's ARM64 tools." },
            { "macOS", ICON_FA_LAPTOP, "Built on a Mac. Bundle identifier, version, minimum macOS and privacy texts are written to Info.plist." },
            { "Linux", ICON_FA_TERMINAL, "Primary platform. Also runs in the Steam Linux Runtime (Steam Deck: 1280x800 borderless)." },
            { "Linux ARM64", ICON_FA_MICROCHIP, "Raspberry Pi 4 / 5 (64-bit OS), ARM laptops and boards: built on ARM64 Linux or cross-built from x86_64 Linux (Tools/Linux)." },
            { "Linux ARM (32-bit)", ICON_FA_MICROCHIP, "ARMv7 with NEON: Raspberry Pi OS 32-bit, older single-board computers; cross-built from x86_64 Linux (Tools/Linux/make-linux-sysroot.sh armhf)." },
            { "Linux x86 (32-bit)", ICON_FA_TERMINAL, "32-bit x86 PCs (SSE2): cross-built from x86_64 Linux (Tools/Linux/make-linux-sysroot.sh i386)." },
            { "Linux RISC-V", ICON_FA_MICROCHIP, "RISC-V 64 boards (StarFive VisionFive 2, Milk-V, SiFive): cross-built from x86_64 Linux (Tools/Linux/make-linux-sysroot.sh riscv64)." },
            { "Linux PowerPC", ICON_FA_SERVER, "POWER8+ little endian (IBM POWER, Raptor Talos II): cross-built from x86_64 Linux (Tools/Linux/make-linux-sysroot.sh ppc64el)." },
            { "Linux LoongArch", ICON_FA_MICROCHIP, "LoongArch 64 (Loongson 3A5000 / 3A6000): cross-built from x86_64 Linux (Tools/Linux/make-linux-sysroot.sh loong64)." },
            { "Dedicated Server", ICON_FA_SERVER, "Not buildable yet: a headless server player is not part of this engine version (built games run as a server with --server)." },
            { "Embedded Linux", ICON_FA_MICROCHIP, "Yocto / Buildroot / AGL devices: Wayland-only player with OpenGL ES, built from the command line with the device SDK." },
            { "FreeBSD", ICON_FA_SERVER, "Cross-built from Linux (Tools/BSD) or built on FreeBSD." },
            { "OpenBSD", ICON_FA_SERVER, "Cross-built from Linux with clang + lld and an OpenBSD sysroot (Tools/BSD), or built on OpenBSD." },
            { "NetBSD", ICON_FA_SERVER, "Cross-built from Linux with clang + lld and a NetBSD sysroot (Tools/BSD), or built on NetBSD." },
            { "GNU Hurd", ICON_FA_SERVER, "Debian GNU/Hurd: cross-built from Linux (Tools/Hurd/make-sysroot.sh) or built on Hurd; X11 with Mesa software OpenGL." },
            { "Android", ICON_FA_MOBILE_SCREEN, "Signed APK built from this editor with the Android SDK, NDK and a JDK (OpenGL ES 3)." },
            { "Android Automotive", ICON_FA_CAR, "Android Automotive OS APK (system bars stay visible), same tools as Android." },
            { "Android TV", ICON_FA_TV, "Android TV / Google TV APK: TV launcher banner, remote (D-pad, OK, Back) and gamepad, no touchscreen needed." },
            { "ChromeOS", ICON_FA_LAPTOP, "Chromebook APK (Android apps on ChromeOS): resizable window, keyboard, mouse and touchpad; the Linux build also runs in ChromeOS Linux." },
            { "Android XR", ICON_FA_VR_CARDBOARD, "Android XR headsets such as Samsung Galaxy XR (arm64): OpenXR in Full Space with the bundled Khronos loader; same tools as Android." },
            { "Meta Quest", ICON_FA_VR_CARDBOARD, "Meta Quest 2 / Pro / 3 / 3S APK (arm64): OpenXR with the bundled Khronos loader, the game starts in VR; same tools as Android." },
            { "iOS", ICON_FA_TABLET_SCREEN_BUTTON, "iPhone / iPad app (Metal) built on a Mac with Xcode: without a Team ID for the iOS Simulator, with a Team ID signed for devices (.app + .ipa)." },
            { "tvOS", ICON_FA_TV, "Not buildable yet: the Apple TV player is not part of this engine version (it needs a Mac with Xcode)." },
            { "visionOS", ICON_FA_VR_CARDBOARD, "Not buildable yet: the Apple Vision Pro player is not part of this engine version (it needs a Mac with Xcode)." },
            { "Web", ICON_FA_GLOBE, "WebAssembly + WebGL 2 for browsers (Chrome, Edge, Firefox, Safari 15+): the player is compiled with Emscripten (emsdk) the first time, the game is packaged as a static web site (index.html + Build/)." },
            { "Universal Windows Platform", ICON_FA_WINDOW_MAXIMIZE, "Not buildable yet: the UWP player is not part of this engine version (the Windows player runs on Windows 10 / 11)." },
            { "QNX", ICON_FA_GAUGE_HIGH, "Built with the QNX SDP from the command line (Tools/QNX, Docs/Automotive.md); OpenGL ES 3 on QNX Screen." },
        };
        return s_Platforms;
    }

    bool BuildPipeline::CanBuild(const std::string& platform)
    {
        // Platform modülü hazır mı (araç zinciri bu bilgisayarda): bu PC, Android SDK, MinGW (Windows), FreeBSD sistem kökü
        return PlatformModules::IsReady(platform.empty() ? HostPlatform() : platform);
    }

    std::string BuildPipeline::DefaultIdentifier(const ProjectConfig& config)
    {
        // Java paket / Apple paket kimliği parçası: harf, rakam, _ ; rakamla başlamaz
        auto part = [](const std::string& s, const char* fallback) {
            std::string out;
            for (char c : s)
            {
                if (c == ' ' || c == '-')
                    out += '_';
                else if (std::isalnum((unsigned char)c) || c == '_')
                    out += (char)std::tolower((unsigned char)c);
            }
            if (out.empty())
                out = fallback;
            if (std::isdigit((unsigned char)out[0]))
                out = "g" + out;
            return out;
        };
        return "com." + part(config.Organization, "conqueror") + "." + part(config.Name, "game");
    }

    fs::path BuildPipeline::PortablePackagePath(const fs::path& outputDir, const ProjectConfig& config)
    {
        return outputDir / (SanitizeName(config.Name) + GamePackage::Extension);
    }

    std::vector<BuildPipeline::PortableBlocker> BuildPipeline::FindPortableBlockers(const fs::path& projectDir)
    {
        std::vector<PortableBlocker> list;
        std::error_code ec;
        for (const char* sub : { "Assets", "Packages" })
        {
            const fs::path root = projectDir / sub;
            if (!fs::is_directory(root, ec))
                continue;
            for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
                 !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            {
                const fs::path& p = it->path();
                if (SkipName(p))
                {
                    if (it->is_directory(ec))
                        it.disable_recursion_pending();
                    continue;
                }
                if (!it->is_regular_file(ec))
                    continue;
                if (const LanguageInfo* l = ScriptLanguageOf(p); l && GamePackage::IsNativeLanguage(l->Id))
                    list.push_back({ fs::relative(p, projectDir, ec).generic_string(), l->Name });
            }
        }
        std::sort(list.begin(), list.end(), [](const PortableBlocker& a, const PortableBlocker& b) { return a.Path < b.Path; });
        return list;
    }

    fs::path BuildPipeline::FindEngineRoot(const fs::path& binDir)
    {
        std::error_code ec;
        fs::path probe = binDir;
        for (int i = 0; i < 8 && !probe.empty(); ++i)
        {
            if (fs::is_directory(probe / "Resources" / "Fonts", ec) && fs::is_directory(probe / "Engine" / "src" / "Shaders", ec))
                return probe;
            if (!probe.has_parent_path() || probe.parent_path() == probe)
                break;
            probe = probe.parent_path();
        }
        return {};
    }

    bool BuildPipeline::Launch(const fs::path& executable, std::string* error)
    {
        // Taşınabilir oyun paketi: editörün yanındaki oyuncu (ConquerorsRuntime <paket>)
        if (executable.extension() == GamePackage::Extension)
        {
            std::error_code ec;
            const fs::path runtime = ExecutableNames::Find(DynamicLibrary::ExecutableDirectory(), ExecutableNames::Runtime, ExecutableNames::RuntimeLegacy,
                                                           ExecutableNames::HostIsWindows());
            if (!fs::exists(runtime, ec))
            {
                if (error) *error = "The Conqueror player (" + runtime.string() + ") was not found next to the editor";
                return false;
            }
#ifdef _WIN32
            std::wstring cmd = L"\"" + runtime.wstring() + L"\" \"" + executable.wstring() + L"\"";
            const std::wstring dir = runtime.parent_path().wstring();
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, dir.c_str(), &si, &pi))
            {
                if (error) *error = "CreateProcess failed";
                return false;
            }
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return true;
#else
            const std::string exe = runtime.string(), pkg = executable.string(), dir = runtime.parent_path().string();
            const pid_t pid = fork();
            if (pid < 0)
            {
                if (error) *error = "fork failed";
                return false;
            }
            if (pid == 0)
            {
                if (fork() != 0)
                    _exit(0);
                setsid();
                if (chdir(dir.c_str()) != 0)
                    _exit(127);
                execl(exe.c_str(), exe.c_str(), pkg.c_str(), (char*)nullptr);
                _exit(127);
            }
            int status = 0;
            waitpid(pid, &status, 0);
            return true;
#endif
        }
        // Web derlemesi (index.html): file:// ile açılmaz; motorun Tools/Web/serve.py sunucusu yerelde açar ve tarayıcıyı başlatır
        if (executable.extension() == ".html")
        {
            std::error_code ec;
            fs::path serve;
            for (fs::path probe = DynamicLibrary::ExecutableDirectory(); !probe.empty(); probe = probe.parent_path())
            {
                if (fs::exists(probe / "Tools" / "Web" / "serve.py", ec))
                {
                    serve = probe / "Tools" / "Web" / "serve.py";
                    break;
                }
                if (!probe.has_parent_path() || probe.parent_path() == probe)
                    break;
            }
            if (serve.empty())
            {
                if (error) *error = "Tools/Web/serve.py not found: serve the folder " + executable.parent_path().string() + " with a web server";
                return false;
            }
#ifdef _WIN32
            std::wstring cmd = L"python \"" + serve.wstring() + L"\" \"" + executable.parent_path().wstring() + L"\" --port 0 --open";
            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
            {
                if (error) *error = "Could not start Python (python " + serve.string() + ")";
                return false;
            }
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return true;
#else
            const std::string py = PlatformModules::FindProgram("python3");
            const std::string script = serve.string(), dir = executable.parent_path().string();
            if (py.empty())
            {
                if (error) *error = "python3 not found";
                return false;
            }
            const pid_t pid = fork();
            if (pid < 0)
            {
                if (error) *error = "fork failed";
                return false;
            }
            if (pid == 0)
            {
                if (fork() != 0)
                    _exit(0);
                setsid();
                execl(py.c_str(), py.c_str(), script.c_str(), dir.c_str(), "--port", "0", "--open", (char*)nullptr);
                _exit(127);
            }
            int status = 0;
            waitpid(pid, &status, 0);
            return true;
#endif
        }
#ifdef _WIN32
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::wstring cmd = L"\"" + executable.wstring() + L"\"";
        std::wstring dir = executable.parent_path().wstring();
        if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, DETACHED_PROCESS, nullptr, dir.c_str(), &si, &pi))
        {
            if (error) *error = "CreateProcess failed";
            return false;
        }
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return true;
#else
        // fork sonrası çocukta yalnızca async-signal-safe çağrılar: dizgiler önceden hazırlanır
        const std::string exe = executable.string();
        const std::string dir = executable.parent_path().string();
        // Çapraz derlenmiş Windows oyunu: Wine ile (kuruluysa)
        const bool windowsExe = executable.extension() == ".exe";
        const std::string wine = windowsExe ? PlatformModules::FindProgram("wine") : std::string();
        if (windowsExe && wine.empty())
        {
            if (error) *error = "Wine is not installed: copy the game folder to a Windows PC to run it";
            return false;
        }
        const pid_t pid = fork();
        if (pid < 0)
        {
            if (error) *error = "fork failed";
            return false;
        }
        if (pid == 0)
        {
            // Torun süreç: editörden bağımsız (zombi bırakmaz)
            if (fork() != 0)
                _exit(0);
            setsid();
            if (chdir(dir.c_str()) != 0)
                _exit(127);
            if (windowsExe)
                execl(wine.c_str(), wine.c_str(), exe.c_str(), (char*)nullptr);
            else
                execl(exe.c_str(), exe.c_str(), (char*)nullptr);
            _exit(127);
        }
        int status = 0;
        waitpid(pid, &status, 0);
        return true;
#endif
    }

    bool BuildPipeline::Start(const BuildOptions& options)
    {
        if (m_Running.load())
            return false;
        // Sprite Atlas paketleri oyunla gider: eskiyse derlemeden önce yeniden paketle
        SpriteAtlases::PackAllIfStale();
        if (m_Thread.joinable())
            m_Thread.join();
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            m_Log.clear();
            m_Step = "Starting";
            m_Result = BuildReport{};
            m_AllResults.clear();
        }
        m_Cancel = false;
        m_HasResult = false;
        m_Progress = 0.0f;
        m_Running = true;
        m_Thread = std::thread([this, options]() {
            BuildReport report = Run(
                options,
                [this](float p, const std::string& step) {
                    m_Progress = p;
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_Step = step;
                },
                [this](const std::string& line) {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_Log.push_back(line);
                    if (m_Log.size() > 4000)
                        m_Log.erase(m_Log.begin(), m_Log.begin() + 1000);
                },
                &m_Cancel);
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_Result = report;
                m_Step = report.Success ? "Done" : "Failed";
            }
            m_Progress = 1.0f;
            m_HasResult = true;
            m_Running = false;
        });
        return true;
    }

    std::string BuildPipeline::GetStep() const
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        return m_Step;
    }

    std::vector<std::string> BuildPipeline::GetLog() const
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        return m_Log;
    }

    bool BuildPipeline::StartAll(const BuildOptions& base, const std::vector<std::string>& platforms)
    {
        if (m_Running.load() || platforms.empty())
            return false;
        if (m_Thread.joinable())
            m_Thread.join();
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            m_Log.clear();
            m_Step = "Starting";
            m_Result = BuildReport{};
            m_AllResults.clear();
        }
        m_Cancel = false;
        m_HasResult = false;
        m_Progress = 0.0f;
        m_Running = true;
        m_Thread = std::thread([this, base, platforms]() {
            const auto start = std::chrono::steady_clock::now();
            BuildReport total;
            total.Success = true;
            const float n = (float)platforms.size();
            for (size_t i = 0; i < platforms.size() && !m_Cancel.load(); ++i)
            {
                const std::string& platform = platforms[i];
                BuildOptions o = base;
                o.Config.TargetPlatform = platform;
                // Taşınabilir paket tek dosyadır: Builds/<Oyun>.cqspace (platform klasörü yok)
                o.OutputDir = IsPortable(platform) ? base.OutputDir : base.OutputDir / platform;
                o.RunAfterBuild = false;
                {
                    std::lock_guard<std::mutex> lock(m_Mutex);
                    m_Log.push_back("######## " + platform + " (" + std::to_string(i + 1) + " / " + std::to_string(platforms.size()) + ")");
                }
                BuildReport r = Run(
                    o,
                    [this, i, n, platform](float p, const std::string& step) {
                        m_Progress = ((float)i + p) / n;
                        std::lock_guard<std::mutex> lock(m_Mutex);
                        m_Step = platform + ": " + step;
                    },
                    [this](const std::string& line) {
                        std::lock_guard<std::mutex> lock(m_Mutex);
                        m_Log.push_back(line);
                        if (m_Log.size() > 4000)
                            m_Log.erase(m_Log.begin(), m_Log.begin() + 1000);
                    },
                    &m_Cancel);
                total.Files += r.Files;
                total.Bytes += r.Bytes;
                if (!r.Success)
                {
                    total.Success = false;
                    total.Error += (total.Error.empty() ? "" : "; ") + platform + ": " + r.Error;
                }
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_AllResults.emplace_back(platform, r);
            }
            if (m_Cancel.load())
            {
                total.Success = false;
                total.Error = "Cancelled";
            }
            total.Seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            {
                std::lock_guard<std::mutex> lock(m_Mutex);
                m_Result = total;
                m_Step = total.Success ? "Done" : "Failed";
            }
            m_Progress = 1.0f;
            m_HasResult = true;
            m_Running = false;
        });
        return true;
    }

    std::vector<std::pair<std::string, BuildReport>> BuildPipeline::GetAllResults() const
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        return m_AllResults;
    }

    BuildReport BuildPipeline::GetResult() const
    {
        std::lock_guard<std::mutex> lock(m_Mutex);
        return m_Result;
    }

    BuildReport BuildPipeline::Run(const BuildOptions& o, const std::function<void(float, const std::string&)>& progress,
                                   const std::function<void(const std::string&)>& log, const std::atomic<bool>* cancel)
    {
        const auto start = std::chrono::steady_clock::now();
        BuildReport report;
        std::error_code ec;
        // Paketleyiciler / araç zinciri dosyaları editörün klasöründen yukarı doğru aranır; derleme klasörü kaynak ağacının dışındaysa
        // CQ_ENGINE_SOURCE_DIR kaynak kökünü verir (Hub'dan kurulan editörde Tools/ zaten kurulumun içinde)
        const char* sourceEnv = std::getenv("CQ_ENGINE_SOURCE_DIR");
        const fs::path sourceProbe = sourceEnv && *sourceEnv ? fs::path(sourceEnv) : o.EngineBinDir;
        auto step = [&](float p, const std::string& s) {
            if (progress) progress(p, s);
            if (log) log("== " + s);
        };
        auto fail = [&](const std::string& error) {
            report.Success = false;
            report.Error = error;
            if (log) log("ERROR: " + error);
            report.Seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            return report;
        };
        auto cancelled = [&]() { return cancel && cancel->load(); };

        // 1) Doğrulama
        const std::string platform = o.Config.TargetPlatform.empty() ? HostPlatform() : o.Config.TargetPlatform;
        if (IsPortable(platform))
            return RunPortableBuild(o, progress, log, cancel);
        step(0.02f, "Validating project");
        // Android / Android Automotive: oyuncu NDK ile her masaüstünden derlenir, APK Tools/Android/package_apk.py ile paketlenir
        const bool android = platform == "Android" || platform == "Android Automotive" || platform == "Android TV" || platform == "ChromeOS" ||
                             platform == "Meta Quest" || platform == "Android XR";
        // Linux'tan çapraz derleme: Windows (MinGW-w64), FreeBSD / OpenBSD / NetBSD / GNU Hurd (clang + sistem kökü); oyuncu ilk seferde derlenir
        // SysrootDefine / LldDefine: toolchain dosyasının beklediği CMake değişkeni (boşsa ortam değişkeninin adı); Extra: ek tanımlar
        struct CrossTarget { const char* Platform; const char* Toolchain; const char* SysrootVar; const char* LldVar; const char* RootEnv; const char* BuildDir;
                             const char* SysrootDefine = ""; const char* LldDefine = ""; const char* Extra = ""; };
        static const CrossTarget kCross[] = {
            { "Windows", "Tools/Windows/mingw-w64.toolchain.cmake", "", "", "CQ_WINDOWS_BUILD_ROOT", "build-windows" },
            { "FreeBSD", "Tools/BSD/freebsd-cross.toolchain.cmake", "CQ_FREEBSD_SYSROOT", "CQ_FREEBSD_LLD", "CQ_FREEBSD_BUILD_ROOT", "build-freebsd" },
            { "OpenBSD", "Tools/BSD/openbsd-cross.toolchain.cmake", "CQ_OPENBSD_SYSROOT", "CQ_BSD_LLD", "CQ_OPENBSD_BUILD_ROOT", "build-openbsd" },
            { "NetBSD", "Tools/BSD/netbsd-cross.toolchain.cmake", "CQ_NETBSD_SYSROOT", "CQ_BSD_LLD", "CQ_NETBSD_BUILD_ROOT", "build-netbsd" },
            { "GNU Hurd", "Tools/Hurd/hurd-cross.toolchain.cmake", "CQ_HURD_SYSROOT", "CQ_HURD_LLD", "CQ_HURD_BUILD_ROOT", "build-hurd" },
            { "Linux ARM64", "Tools/Linux/arm64-cross.toolchain.cmake", "CQ_ARM64_SYSROOT", "CQ_ARM64_LLD", "CQ_ARM64_BUILD_ROOT", "build-linux-arm64" },
            { "Linux ARM (32-bit)", "Tools/Linux/linux-cross.toolchain.cmake", "CQ_LINUX_ARMHF_SYSROOT", "CQ_LINUX_LLD", "CQ_LINUX_ARMHF_BUILD_ROOT",
              "build-linux-armhf", "CQ_LINUX_SYSROOT", "CQ_LINUX_LLD", " -DCQ_LINUX_ARCH=armhf -DGLFW_BUILD_WAYLAND=OFF" },
            { "Linux x86 (32-bit)", "Tools/Linux/linux-cross.toolchain.cmake", "CQ_LINUX_I386_SYSROOT", "CQ_LINUX_LLD", "CQ_LINUX_I386_BUILD_ROOT",
              "build-linux-i386", "CQ_LINUX_SYSROOT", "CQ_LINUX_LLD", " -DCQ_LINUX_ARCH=i386 -DGLFW_BUILD_WAYLAND=OFF" },
            { "Linux RISC-V", "Tools/Linux/linux-cross.toolchain.cmake", "CQ_LINUX_RISCV64_SYSROOT", "CQ_LINUX_LLD", "CQ_LINUX_RISCV64_BUILD_ROOT",
              "build-linux-riscv64", "CQ_LINUX_SYSROOT", "CQ_LINUX_LLD", " -DCQ_LINUX_ARCH=riscv64 -DGLFW_BUILD_WAYLAND=OFF" },
            { "Linux PowerPC", "Tools/Linux/linux-cross.toolchain.cmake", "CQ_LINUX_PPC64EL_SYSROOT", "CQ_LINUX_LLD", "CQ_LINUX_PPC64EL_BUILD_ROOT",
              "build-linux-ppc64el", "CQ_LINUX_SYSROOT", "CQ_LINUX_LLD", " -DCQ_LINUX_ARCH=ppc64el -DGLFW_BUILD_WAYLAND=OFF" },
            { "Linux LoongArch", "Tools/Linux/linux-cross.toolchain.cmake", "CQ_LINUX_LOONG64_SYSROOT", "CQ_LINUX_LLD", "CQ_LINUX_LOONG64_BUILD_ROOT",
              "build-linux-loong64", "CQ_LINUX_SYSROOT", "CQ_LINUX_LLD", " -DCQ_LINUX_ARCH=loong64 -DGLFW_BUILD_WAYLAND=OFF" },
        };
        const CrossTarget* crossTarget = nullptr;
        for (const auto& t : kCross)
            if (platform == t.Platform)
                crossTarget = &t;
        // Web: oyuncu Emscripten ile derlenir (Tools/Web/package_web.py --build), oyun dosyaları tek veri dosyasına paketlenir
        const bool web = platform == "Web";
        // iOS / iPadOS: oyuncu Xcode'un iOS SDK'sıyla derlenir (Tools/iOS/package_ios.py), oyun dosyaları .app/game'e girer
        const bool ios = platform == "iOS";
        const bool packaged = android || web || ios;   // oyuncu ikilisi oyun klasörüne kopyalanmaz, paketleyici ekler
        const bool cross = !packaged && platform != HostPlatform() && crossTarget;
        // Hub modülünün hazır oyuncusu varsa araç zinciri gerekmez (47); Android paketlemesi yine SDK ister
        const bool prebuiltReady = !android && platform != HostPlatform() && !Installs::PrebuiltPlayerDir(o.EngineBinDir, platform).empty();
        if (!prebuiltReady)
        {
            const PlatformModules::Module module = PlatformModules::Detect(platform);
            if (module.State != PlatformModules::Status::Ready)
                return fail(platform + " cannot be built on this computer: " + module.Detail +
                            (module.Install.empty() ? std::string(".") : ". Install: " + module.Install));
        }
        // Kaynaktan derlenemeyen hedefler (Embedded Linux ...) Hub modülünün hazır oyuncusuyla derlenir (47)
        if (!packaged && !cross && platform != HostPlatform() && Installs::PrebuiltPlayerDir(o.EngineBinDir, platform).empty())
            return fail("Target platform " + platform + " cannot be built on " + HostPlatform() + ".");
        const auto scenes = o.Config.GetBuildScenes();
        if (scenes.empty())
            return fail("No scenes in Build Settings. Add the open scene with \"Add Open Scenes\".");
        for (const auto& s : scenes)
            if (!fs::exists(o.ProjectDir / s, ec))
                return fail("Scene missing: " + s);
        if (o.OutputDir.empty())
            return fail("No output folder");
        // Proje klasörünün kendisine ya da Assets içine derleme yapılmasını engelle
        const fs::path outCanon = fs::weakly_canonical(o.OutputDir, ec);
        const fs::path projCanon = fs::weakly_canonical(o.ProjectDir, ec);
        if (outCanon == projCanon || outCanon.string().rfind((projCanon / "Assets").string(), 0) == 0)
            return fail("The output folder cannot be the project or its Assets folder");

        // 2) Oyuncu (runtime) ikilisi
        step(0.08f, "Locating the player executable");
        const bool targetWindows = platform == "Windows";
        fs::path playerBinDir = o.EngineBinDir;     // oyuncu ve DLL / dylib'leri
        fs::path playerLibDir;                      // Linux / FreeBSD paylaşımlı kitaplıkları (lib/)
        // 47: Hub'dan kurulan platform modülünün hazır derlenmiş oyuncusu (kullanıcı araç zinciri kurmaz, kaynaktan derlenmez)
        const fs::path prebuiltPlayer = !packaged && platform != HostPlatform() ? Installs::PrebuiltPlayerDir(o.EngineBinDir, platform) : fs::path();
        if (!prebuiltPlayer.empty())
        {
            playerBinDir = prebuiltPlayer / "bin";
            playerLibDir = prebuiltPlayer / "lib";
            if (log) log("Using the prebuilt " + platform + " player of the " + Installs::PlatformModuleId(platform) + " module: " + prebuiltPlayer.string());
        }
        else if (cross)
        {
            // Motor kaynak ağacı (araç zinciri dosyası) editör ikilisinin klasöründen yukarı doğru aranır
            const char* toolchainRel = crossTarget->Toolchain;
            fs::path source;
            for (fs::path probe = sourceProbe; !probe.empty(); probe = probe.parent_path())
            {
                if (fs::exists(probe / toolchainRel, ec) && fs::exists(probe / "CMakeLists.txt", ec))
                {
                    source = probe;
                    break;
                }
                if (!probe.has_parent_path() || probe.parent_path() == probe)
                    break;
            }
            if (source.empty())
                return fail(std::string("Engine source tree (") + toolchainRel + ") not found near " + o.EngineBinDir.string() +
                            ": cross builds compile the player from the engine source");
            // Oyuncu derleme klasörü: CQ_WINDOWS_BUILD_ROOT / CQ_FREEBSD_BUILD_ROOT ya da kaynak kökünde build-windows / build-freebsd
            const char* rootEnv = std::getenv(crossTarget->RootEnv);
            const fs::path buildRoot = rootEnv && *rootEnv ? fs::path(rootEnv) : source / crossTarget->BuildDir;
            const fs::path crossExe = ExecutableNames::Find(buildRoot / "bin", ExecutableNames::Runtime, ExecutableNames::RuntimeLegacy, targetWindows);
            const unsigned jobs = std::max(2u, std::thread::hardware_concurrency());
            if (!fs::exists(buildRoot / "CMakeCache.txt", ec))
            {
                step(0.09f, "Configuring the " + platform + " player (first build only)");
                std::string configure = "cmake -S \"" + source.string() + "\" -B \"" + buildRoot.string() + "\"";
                if (!PlatformModules::FindProgram("ninja").empty())
                    configure += " -G Ninja";
                configure += " -DCMAKE_TOOLCHAIN_FILE=\"" + (source / toolchainRel).string() + "\" -DCMAKE_BUILD_TYPE=Release -DCQ_RUNTIME_ONLY=ON";
                if (const char* sysroot = *crossTarget->SysrootVar ? std::getenv(crossTarget->SysrootVar) : nullptr; sysroot && *sysroot)
                    configure += std::string(" -D") + (*crossTarget->SysrootDefine ? crossTarget->SysrootDefine : crossTarget->SysrootVar) + "=\"" + sysroot + "\"";
                if (const char* lld = *crossTarget->LldVar ? std::getenv(crossTarget->LldVar) : nullptr; lld && *lld)
                    configure += std::string(" -D") + (*crossTarget->LldDefine ? crossTarget->LldDefine : crossTarget->LldVar) + "=\"" + lld + "\"";
                configure += crossTarget->Extra;
                if (platform == "GNU Hurd")
                    configure += " -DGLFW_BUILD_WAYLAND=OFF";
                const int rc = RunCommand(configure, log);
                if (rc != 0)
                    return fail("Configuring the " + platform + " player failed (exit code " + std::to_string(rc) + "), see the log");
            }
            // Her derlemede güncellenir (kaynak değiştiyse yalnız değişenler derlenir)
            step(0.1f, "Compiling the " + platform + " player (the first time takes several minutes)");
            const int rc = RunCommand("cmake --build \"" + buildRoot.string() + "\" --target ConquerorRuntime -j" + std::to_string(jobs), log);
            if (rc != 0 || !fs::exists(crossExe, ec))
                return fail("Compiling the " + platform + " player failed (exit code " + std::to_string(rc) + "), see the log");
            playerBinDir = buildRoot / "bin";
            playerLibDir = buildRoot / "lib";
        }
        const fs::path runtimeExe = ExecutableNames::Find(playerBinDir, ExecutableNames::Runtime, ExecutableNames::RuntimeLegacy, targetWindows);
        if (!packaged && !cross && !fs::exists(runtimeExe, ec))
        {
            const fs::path buildDir = o.EngineBinDir.parent_path();
            if (!o.BuildRuntimeIfMissing || !fs::exists(buildDir / "CMakeCache.txt", ec))
                return fail("Player executable not found: " + runtimeExe.string());
            step(0.1f, "Compiling the player (cmake --build)");
            const unsigned jobs = std::max(2u, std::thread::hardware_concurrency());
            const int rc = RunCommand("cmake --build \"" + buildDir.string() + "\" --target ConquerorRuntime -j" + std::to_string(jobs), log);
            if (rc != 0 || !fs::exists(runtimeExe, ec))
                return fail("Compiling the player failed (exit code " + std::to_string(rc) + ")");
        }
        if (cancelled())
            return fail("Cancelled");

        // 3) Çıktı klasörü: önceki derleme ise temizlenir, başka dosyalar içeriyorsa dokunulmaz
        step(0.15f, "Preparing " + o.OutputDir.string());
        if (fs::exists(o.OutputDir, ec) && !fs::is_empty(o.OutputDir, ec))
        {
            if (!fs::exists(o.OutputDir / kBuildMarker, ec))
                return fail("Output folder is not empty and is not a previous build: " + o.OutputDir.string());
            for (const auto& entry : fs::directory_iterator(o.OutputDir, ec))
                fs::remove_all(entry.path(), ec);
            if (ec)
                return fail("Cannot clean the output folder: " + ec.message());
        }
        fs::create_directories(o.OutputDir, ec);
        if (ec)
            return fail("Cannot create the output folder: " + ec.message());

        CopyStats stats;
        std::string error;
        const std::string product = SanitizeName(o.Config.Name);
        // Android: oyun dosyaları APK'ya girmeden önce burada toplanır (masaüstünde oyun klasörünün kendisi)
        const fs::path dataDir = android ? o.OutputDir / "AndroidData" : web ? o.OutputDir / "WebData" : ios ? o.OutputDir / "iOSData" : o.OutputDir;
        if (packaged)
            fs::create_directories(dataDir, ec);

        // 4) Çalıştırılabilir ve motor kitaplığı
        const fs::path exe = o.OutputDir / (product + (targetWindows ? ".exe" : ""));
        if (!packaged)
        {
        step(0.2f, "Copying the player");
        if (!CopyTree(runtimeExe, exe, stats, error, cancel))
            return fail(error);
#ifndef _WIN32
        fs::permissions(exe, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec);
#endif
        report.Executable = exe;
        if (targetWindows)
        {
            // Windows: oyuncunun yanındaki DLL'ler (MinGW derlemesi C++ çalışma zamanını statik bağlar)
            for (const auto& entry : fs::directory_iterator(playerBinDir, ec))
                if (entry.path().extension() == ".dll")
                    if (!CopyTree(entry.path(), o.OutputDir / entry.path().filename(), stats, error, cancel))
                        return fail(error);
        }
        else if (cross || !prebuiltPlayer.empty())
        {
            // FreeBSD / OpenBSD / NetBSD / GNU Hurd / hazır oyuncu modülü: oyuncunun paylaşımlı kitaplıkları lib/ altında (Linux düzeni)
            for (const auto& entry : fs::directory_iterator(playerLibDir, ec))
                if (entry.path().filename().string().find(".so") != std::string::npos)
                    if (!CopyTree(fs::canonical(entry.path(), ec), o.OutputDir / "lib" / entry.path().filename(), stats, error, cancel))
                        return fail(error);
        }
        else
        {
#if defined(_WIN32)
        for (const auto& entry : fs::directory_iterator(o.EngineBinDir, ec))
            if (entry.path().extension() == ".dll")
                if (!CopyTree(entry.path(), o.OutputDir / entry.path().filename(), stats, error, cancel))
                    return fail(error);
#elif defined(__APPLE__)
        // macOS'ta motor statik; editörün yanında paketlenmiş dinamik kitaplıklar (ör. libMoltenVK.dylib) oyuna taşınır
        for (const auto& entry : fs::directory_iterator(o.EngineBinDir, ec))
            if (entry.path().extension() == ".dylib")
                if (!CopyTree(entry.path(), o.OutputDir / entry.path().filename(), stats, error, cancel))
                    return fail(error);
#else
        {
            // Motorun paylaşımlı kitaplıkları (libEngine + yerleşik zlib): oyun kendi lib/ klasöründen yükler
            fs::path libDir = o.EngineBinDir.parent_path() / "lib";
            if (!fs::exists(libDir / "libEngine.so", ec))
                libDir = o.EngineBinDir;
            if (!fs::exists(libDir / "libEngine.so", ec))
                return fail("libEngine.so not found next to the editor");
            for (const auto& entry : fs::directory_iterator(libDir, ec))
            {
                const std::string name = entry.path().filename().string();
                if (name.find(".so") == std::string::npos)
                    continue;
                // Sembolik bağlar hedef dosya olarak kopyalanır (sürüm adları korunur)
                if (!CopyTree(fs::canonical(entry.path(), ec), o.OutputDir / "lib" / name, stats, error, cancel))
                    return fail(error);
            }
        }
#endif
        }
        }

        // 5) Proje içeriği
        step(0.35f, "Copying Assets");
        // Leave AssetBundle Assets Out: paketlere atanmış varlıklar (ve yan dosyaları) kopyalanmaz
        s_BundledAssets.clear();
        s_BundleProjectDir = o.ProjectDir;
        if (o.Config.Build.ExcludeBundledAssets)
            for (const auto& name : AssetBundleBuilder::GetAllBundleNames())
                for (const auto& f : AssetBundleBuilder::GetAssetsInBundle(name))
                    s_BundledAssets.insert(f);
        const bool copied = CopyTree(o.ProjectDir / "Assets", dataDir / "Assets", stats, error, cancel);
        if (!s_BundledAssets.empty())
            CQ_CORE_INFO("[Build] {0} asset(s) left out (in AssetBundles)", s_BundledAssets.size());
        s_BundledAssets.clear();
        if (!copied)
            return fail(error);
        CrunchTextures(dataDir / "Assets");
        step(0.55f, "Copying Packages");
        if (!CopyTree(o.ProjectDir / "Packages", dataDir / "Packages", stats, error, cancel))
            return fail(error);
        if (!packaged && fs::is_directory(o.ProjectDir / "Plugins", ec))
            if (!CopyTree(o.ProjectDir / "Plugins", o.OutputDir, stats, error, cancel))   // steam_api vb. oyunun yanına
                return fail(error);

        // 5b) Native Script C++ kaynakları (ScriptableEntity + CQ_NATIVE_SCRIPT): derlenip oyunun NativeScripts/ klasörüne
        //     (oyuncu derleyici aramaz). Kitaplık bu bilgisayarın mimarisi içindir: çapraz / Android derlemede atlanır.
        {
            std::vector<fs::path> nativeSources;
            for (auto it = fs::recursive_directory_iterator(o.ProjectDir / "Assets", fs::directory_options::skip_permission_denied, ec);
                 it != fs::recursive_directory_iterator(); it.increment(ec))
            {
                if (ec || !it->is_regular_file(ec) || !NativeScriptCompiler::IsSource(it->path().string()))
                    continue;
                std::ifstream in(it->path());
                std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                if (text.find("CQ_NATIVE_SCRIPT(") != std::string::npos)
                    nativeSources.push_back(it->path());
            }
            if (!nativeSources.empty() && (packaged || cross))
            {
                report.Warnings.push_back("Native C++ scripts are packaged only for " + HostPlatform() + " builds; " + platform + " skips them");
                if (log) log("WARNING: " + report.Warnings.back());
            }
            else if (!nativeSources.empty())
            {
                step(0.6f, "Compiling native scripts");
                for (const auto& src : nativeSources)
                {
                    const auto r = NativeScriptCompiler::Compile(src, false);
                    if (!r.Success)
                        return fail("Native script " + src.filename().string() + " does not compile:\n" + r.Log);
                    if (!CopyTree(r.Library, dataDir / "NativeScripts" / r.Library.filename(), stats, error, cancel))
                        return fail(error);
                }
            }
        }

        // 6) Motor kaynakları (gölgelendiriciler, yazı tipleri, dokular, gökyüzü)
        step(0.7f, "Copying engine resources");
        const fs::path root = FindEngineRoot(o.EngineBinDir);
        if (root.empty())
            return fail("Engine resources (Resources/, Engine/src/Shaders) not found near " + o.EngineBinDir.string());
        const fs::path shaders = fs::is_directory(o.EngineBinDir / "Engine" / "src" / "Shaders", ec) ? o.EngineBinDir / "Engine" / "src" / "Shaders"
                                                                                                    : root / "Engine" / "src" / "Shaders";
        if (!CopyTree(shaders, dataDir / "Engine" / "src" / "Shaders", stats, error, cancel))
            return fail(error);
        {
            // Varsayılan giriş eşlemeleri (default.cqinput) oyunda zorunlu: editörün yanında yoksa kaynak ağacında aranır
            fs::path inputDir = root / "Engine" / "src" / "Core" / "Input";
            for (fs::path probe = o.EngineBinDir; !fs::exists(inputDir / "default.cqinput", ec) && !probe.empty() && probe.has_parent_path() &&
                                                  probe.parent_path() != probe;
                 probe = probe.parent_path())
                inputDir = probe / "Engine" / "src" / "Core" / "Input";
            if (!fs::exists(inputDir / "default.cqinput", ec))
                return fail("Engine input configuration (Engine/src/Core/Input/default.cqinput) not found");
            if (!CopyTree(inputDir / "default.cqinput", dataDir / "Engine" / "src" / "Core" / "Input" / "default.cqinput", stats, error, cancel))
                return fail(error);
        }
        for (const char* dir : kEngineResourceDirs)
            if (!CopyTree(root / dir, dataDir / dir, stats, error, cancel))
                return fail(error);
        // Varsa SPIR-V önbelleği (ilk açılışta derlemeyi atlar; Android'in OpenGL ES hedefi farklı olduğundan alınmaz)
        if (!packaged && fs::is_directory(o.EngineBinDir / "Cache", ec))
            CopyTree(o.EngineBinDir / "Cache", dataDir / "Cache", stats, error, cancel);

        // 7) Proje dosyası: başlangıç sahnesi = ilk derleme sahnesi
        step(0.9f, "Writing project file");
        {
            auto project = std::make_shared<Project>();
            project->GetConfig() = o.Config;
            project->GetConfig().StartScene = scenes.front();
            // Gözlük platformu: oyun VR'da açılır (Initialize XR on Startup)
            if (platform == "Meta Quest" || platform == "Android XR")
            {
                project->GetConfig().XR.InitializeOnStartup = true;
                project->GetConfig().XR.OpenXR = true;
            }
            const fs::path projFile = dataDir / (o.ProjectFile.empty() ? product + ".cqproj" : o.ProjectFile.filename().string());
            if (!ProjectSerializer(project).Serialize(projFile))
                return fail("Cannot write " + projFile.string());
            ++stats.Files;
        }

        // 8) Derleme bilgisi (bir sonraki derlemede bu klasörün güvenle temizlenebileceğini gösterir)
        {
            YAML::Emitter out;
            std::time_t t = std::time(nullptr);
            char date[64];
            std::strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
            out << YAML::BeginMap;
            out << YAML::Key << "Product" << YAML::Value << o.Config.Name;
            out << YAML::Key << "Version" << YAML::Value << o.Config.Version;
            out << YAML::Key << "Platform" << YAML::Value << platform;
            out << YAML::Key << "Engine" << YAML::Value << CQ_ENGINE_VERSION;
            out << YAML::Key << "Date" << YAML::Value << date;
            out << YAML::Key << "Development" << YAML::Value << o.Config.Build.DevelopmentBuild;
            out << YAML::Key << "Scenes" << YAML::Value << YAML::BeginSeq;
            for (const auto& s : scenes)
                out << s;
            out << YAML::EndSeq;
            out << YAML::EndMap;
            std::ofstream f(o.OutputDir / kBuildMarker);
            f << out.c_str();
        }

        // Linux / FreeBSD: oyunun simgesi <ürün>.png (masaüstü kısayolu için; Wayland uygulama kimliği ürün adıdır)
        if (!packaged && !targetWindows && platform != "macOS")
        {
            const fs::path icon = !o.Config.Player.Icon.empty() ? o.ProjectDir / o.Config.Player.Icon
                                                                 : root / "Resources" / "Logo" / "AppIcon" / "conqueror_256.png";
            if (fs::exists(icon, ec))
                fs::copy_file(icon, o.OutputDir / (product + ".png"), fs::copy_options::overwrite_existing, ec);
        }

        // macOS: Info.plist (Project Settings > Player > macOS). Uygulama paketi (.app) sarılırken Contents/ altına girer.
        if (platform == "macOS")
        {
            const auto& m = o.Config.Player.Mac;
            auto esc = [](const std::string& v) {
                std::string r;
                for (char c : v)
                {
                    if (c == '&') r += "&amp;";
                    else if (c == '<') r += "&lt;";
                    else if (c == '>') r += "&gt;";
                    else if (c == '"') r += "&quot;";
                    else r += c;
                }
                return r;
            };
            std::ofstream plist(o.OutputDir / "Info.plist");
            plist << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                     "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                     "<plist version=\"1.0\">\n<dict>\n";
            auto key = [&](const char* k, const std::string& v) { plist << "    <key>" << k << "</key>\n    <string>" << esc(v) << "</string>\n"; };
            key("CFBundleName", o.Config.Name);
            key("CFBundleDisplayName", o.Config.Name);
            key("CFBundleExecutable", product);
            key("CFBundleIdentifier", m.BundleIdentifier.empty() ? DefaultIdentifier(o.Config) : m.BundleIdentifier);
            key("CFBundleShortVersionString", o.Config.Version);
            key("CFBundleVersion", m.BuildNumber.empty() ? std::string("1") : m.BuildNumber);
            key("CFBundlePackageType", "APPL");
            key("LSMinimumSystemVersion", m.MinimumVersion.empty() ? std::string("11.0") : m.MinimumVersion);
            key("LSApplicationCategoryType", m.Category);
            if (!m.CameraUsage.empty())
                key("NSCameraUsageDescription", m.CameraUsage);
            if (!m.MicrophoneUsage.empty())
                key("NSMicrophoneUsageDescription", m.MicrophoneUsage);
            plist << "    <key>NSHighResolutionCapable</key>\n    <true/>\n</dict>\n</plist>\n";
        }

        // 9) Android: NDK ile oyuncu kitaplığı (ilk seferde derlenir, sonra önbellekte) + APK paketleme ve imzalama
        if (android)
        {
            step(0.92f, "Packaging the Android APK (first build compiles the player with the NDK, this takes a while)");
            // Paketleyici motor kaynak ağacında (Tools/Android): editör ikilisinin klasöründen yukarı doğru aranır
            fs::path script;
            for (fs::path probe = sourceProbe; !probe.empty(); probe = probe.parent_path())
            {
                if (fs::exists(probe / "Tools" / "Android" / "package_apk.py", ec))
                {
                    script = probe / "Tools" / "Android" / "package_apk.py";
                    break;
                }
                if (!probe.has_parent_path() || probe.parent_path() == probe)
                    break;
            }
            if (script.empty())
                return fail("Android packager (Tools/Android/package_apk.py) not found near " + o.EngineBinDir.string());
            const fs::path engineSource = script.parent_path().parent_path().parent_path();
            // Google Play: App Bundle (.aab, bundletool + jarsigner), yoksa doğrudan kurulabilen APK
            const bool appBundle = o.Config.Player.Android.AppBundle && !o.RunAfterBuild;
            const fs::path apk = o.OutputDir / (product + (appBundle ? ".aab" : ".apk"));
#ifdef _WIN32
            const std::string python = "python";
#else
            const std::string python = "python3";
#endif
            // NDK derleme klasörleri: CQ_ANDROID_BUILD_ROOT (CI / paylaşılan önbellek) ya da motor kökünde build-android/
            const char* buildRootEnv = std::getenv("CQ_ANDROID_BUILD_ROOT");
            const fs::path buildRoot = buildRootEnv && *buildRootEnv ? fs::path(buildRootEnv) : engineSource / "build-android";
            std::string cmd = python + " \"" + script.string() + "\" \"" + dataDir.string() + "\" --out \"" + apk.string() + "\"";
            // 47: Hub'dan kurulan Android modülünün hazır oyuncusu (NDK gerekmez); yoksa NDK ile derlenir
            const fs::path androidPlayer = Installs::PrebuiltPlayerDir(o.EngineBinDir, platform);
            if (!androidPlayer.empty())
            {
                cmd += " --lib-dir \"" + androidPlayer.string() + "\" --abi arm64-v8a";
                if (log) log("Using the prebuilt Android player of the " + Installs::PlatformModuleId(platform) + " module: " + androidPlayer.string());
            }
            else
                cmd += " --build --build-root \"" + buildRoot.string() + "\"";
            if (platform == "Android Automotive")
                cmd += " --automotive";
            else if (platform == "Android TV")
                cmd += " --tv";
            else if (platform == "ChromeOS")
                cmd += " --chromeos";
            else if (platform == "Meta Quest")
                cmd += " --quest";
            else if (platform == "Android XR")
                cmd += " --androidxr";
            // XR Plug-in Management > ARCore: telefon / tablet AR (ARCore SDK Google Maven'dan)
            if (platform == "Android" && o.Config.XR.ARCore)
                cmd += " --arcore";
            // Project Settings > Player > Android
            {
                const auto& ap = o.Config.Player.Android;
                const std::string package = ap.PackageName.empty() ? DefaultIdentifier(o.Config) : ap.PackageName;
                const bool validPackage = package.find('.') != std::string::npos &&
                                          std::all_of(package.begin(), package.end(), [](char c) { return std::isalnum((unsigned char)c) || c == '.' || c == '_'; });
                if (!validPackage)
                    return fail("Android package name \"" + package + "\" is not valid (letters, digits, _ and at least one dot, e.g. com.company.game).");
                cmd += " --package " + package + " --version-code " + std::to_string(std::max(1, ap.VersionCode));
                static const char* orientations[] = { "sensorLandscape", "landscape", "sensorPortrait", "portrait", "fullSensor" };
                cmd += std::string(" --orientation ") + orientations[std::clamp(ap.Orientation, 0, 4)];
                // Quest yalnız arm64 (CQ_QUEST_ABIS ile emülatör testi için x86_64 de eklenebilir)
                const char* questAbis = std::getenv("CQ_QUEST_ABIS");
                if (platform == "Meta Quest" || platform == "Android XR")
                    cmd += questAbis && *questAbis ? std::string(" ") + questAbis : std::string(" --abi arm64-v8a");
                else
                {
                    if (ap.ARM64)
                        cmd += " --abi arm64-v8a";
                    if (ap.X86_64)
                        cmd += " --abi x86_64";
                }
                auto quoted = [](const std::string& v) { return v.find('"') == std::string::npos; };
                if (!ap.Keystore.empty())
                {
                    fs::path ks = ap.Keystore;
                    if (ks.is_relative())
                        ks = o.ProjectDir / ks;
                    if (!quoted(ks.string()) || !fs::exists(ks, ec))
                        return fail("Android keystore not found: " + ks.string());
                    cmd += " --keystore \"" + ks.string() + "\"";
                    if (const char* pass = std::getenv("CQ_ANDROID_KEYSTORE_PASS"); pass && *pass && quoted(pass))
                        cmd += std::string(" --ks-pass \"") + pass + "\"";
                }
                if (!ap.KeyAlias.empty() && quoted(ap.KeyAlias))
                    cmd += " --key-alias \"" + ap.KeyAlias + "\"";
                // Başlatıcı simgesi: projenin simgesi ya da motor simgesi
                const fs::path icon = !o.Config.Player.Icon.empty() ? o.ProjectDir / o.Config.Player.Icon
                                                                     : root / "Resources" / "Logo" / "AppIcon" / "conqueror_256.png";
                if (fs::exists(icon, ec) && quoted(icon.string()))
                    cmd += " --icon \"" + icon.string() + "\"";
            }
            if (!o.Config.Build.DevelopmentBuild)
                cmd += " --release";
            if (o.RunAfterBuild)
                cmd += " --install --run";
            if (appBundle)
                cmd += " --aab";
            const int rc = RunCommand(cmd, log);
            if (rc != 0 || !fs::exists(apk, ec))
                return fail("Android packaging failed (exit code " + std::to_string(rc) +
                            "). The Android SDK, NDK and a JDK are required, see Docs/Automotive.md.");
            report.Executable = apk;
        }

        // 10) Web: WebAssembly oyuncusu (Emscripten, ilk derlemede birkaç dakika; sonra yalnız değişenler) + veri paketi + sayfa
        if (web)
        {
            step(0.92f, "Packaging for the web (the first build compiles the web player with Emscripten, this takes a while)");
            fs::path script;
            for (fs::path probe = sourceProbe; !probe.empty(); probe = probe.parent_path())
            {
                if (fs::exists(probe / "Tools" / "Web" / "package_web.py", ec))
                {
                    script = probe / "Tools" / "Web" / "package_web.py";
                    break;
                }
                if (!probe.has_parent_path() || probe.parent_path() == probe)
                    break;
            }
            if (script.empty())
                return fail("Web packager (Tools/Web/package_web.py) not found near " + o.EngineBinDir.string());
            const fs::path engineSource = script.parent_path().parent_path().parent_path();
            auto safe = [](const std::string& v) { return v.find('"') == std::string::npos; };
            if (!safe(dataDir.string()) || !safe(o.OutputDir.string()))
                return fail("The output folder path must not contain quotes");
#ifdef _WIN32
            const std::string python = "python";
#else
            const std::string python = "python3";
#endif
            // Oyuncu derleme klasörü: CQ_WEB_BUILD_ROOT ya da motor kökünde build-web/ (web/ tek iş parçacıklı, web-mt/ çok)
            const char* buildRootEnv = std::getenv("CQ_WEB_BUILD_ROOT");
            const fs::path buildRoot = buildRootEnv && *buildRootEnv ? fs::path(buildRootEnv) : engineSource / "build-web";
            std::string cmd = python + " \"" + script.string() + "\" \"" + dataDir.string() + "\" --out \"" + o.OutputDir.string() +
                              "\" --build-root \"" + buildRoot.string() + "\"" + (o.Config.Player.Web.Threads ? " --threads" : " --no-threads");
            // Hub'dan kurulan Web modülünün hazır oyuncusu (47) önce; yoksa Emscripten kuruluysa oyuncu her derlemede güncellenir
            // (yalnız değişenler); o da yoksa önceden derlenmiş oyuncu (CQ_WEB_RUNTIME)
            if (const fs::path webPlayer = Installs::PrebuiltPlayerDir(o.EngineBinDir, "Web"); !webPlayer.empty() && safe(webPlayer.string()))
            {
                cmd += " --runtime \"" + webPlayer.string() + "\"";
                if (log) log("Using the prebuilt Web player of the web module: " + webPlayer.string());
            }
            else if (const std::string emsdk = PlatformModules::FindEmsdk(); !emsdk.empty())
            {
                if (!safe(emsdk))
                    return fail("The Emscripten SDK path must not contain quotes");
                cmd += " --build";
#ifdef _WIN32
                _putenv_s("EMSDK", emsdk.c_str());
#else
                setenv("EMSDK", emsdk.c_str(), 1);
#endif
            }
            else if (const std::string runtime = PlatformModules::FindWebRuntime(); !runtime.empty() && safe(runtime))
                cmd += " --runtime \"" + runtime + "\"";
            const int rc = RunCommand(cmd, log);
            if (rc != 0 || !fs::exists(o.OutputDir / "index.html", ec))
                return fail("Web packaging failed (exit code " + std::to_string(rc) + "), see the log. The Emscripten SDK (emsdk) is needed for the first build.");
            fs::remove_all(dataDir, ec);   // geçici oyun klasörü: veri paketine girdi
            report.Executable = o.OutputDir / "index.html";
        }

        // 11) iOS / iPadOS: oyuncu (ilk derlemede bütün motor iOS için) + .app; Team ID varsa aygıt için imzalı .app + .ipa
        if (ios)
        {
            step(0.92f, "Packaging the iOS app (the first build compiles the iOS player with Xcode, this takes a while)");
            fs::path script;
            for (fs::path probe = sourceProbe; !probe.empty(); probe = probe.parent_path())
            {
                if (fs::exists(probe / "Tools" / "iOS" / "package_ios.py", ec))
                {
                    script = probe / "Tools" / "iOS" / "package_ios.py";
                    break;
                }
                if (!probe.has_parent_path() || probe.parent_path() == probe)
                    break;
            }
            if (script.empty())
                return fail("iOS packager (Tools/iOS/package_ios.py) not found near " + o.EngineBinDir.string());
            const fs::path engineSource = script.parent_path().parent_path().parent_path();
            auto safe = [](const std::string& v) { return v.find('"') == std::string::npos; };
            const fs::path app = o.OutputDir / (product + ".app");
            if (!safe(dataDir.string()) || !safe(app.string()))
                return fail("The output folder path must not contain quotes");
            const auto& ip = o.Config.Player.IOS;
            std::string bundleId = ip.BundleIdentifier;
            if (bundleId.empty())
            {
                // Varsayılan kimlik (com.<şirket>.<ürün>): iOS paket kimliğinde alt çizgi ve boşluk olamaz
                bundleId = DefaultIdentifier(o.Config);
                for (char& c : bundleId)
                    if (!std::isalnum((unsigned char)c) && c != '.')
                        c = '-';
            }
            if (bundleId.find('.') == std::string::npos ||
                !std::all_of(bundleId.begin(), bundleId.end(), [](char c) { return std::isalnum((unsigned char)c) || c == '.' || c == '-'; }))
                return fail("iOS bundle identifier \"" + bundleId + "\" is not valid (letters, digits, - and at least one dot, e.g. com.company.game).");
            // Oyuncu derleme klasörü: CQ_IOS_BUILD_ROOT ya da motor kökünde build-ios/
            const char* buildRootEnv = std::getenv("CQ_IOS_BUILD_ROOT");
            const fs::path buildRoot = buildRootEnv && *buildRootEnv ? fs::path(buildRootEnv) : engineSource / "build-ios";
            std::string cmd = "python3 \"" + script.string() + "\" \"" + dataDir.string() + "\" --out \"" + app.string() + "\" --build-root \"" +
                              buildRoot.string() + "\" --bundle-id " + bundleId;
            if (safe(o.Config.Name) && !o.Config.Name.empty())
                cmd += " --name \"" + o.Config.Name + "\"";
            if (!o.Config.Version.empty() && safe(o.Config.Version))
                cmd += " --version \"" + o.Config.Version + "\"";
            if (!ip.BuildNumber.empty() && safe(ip.BuildNumber))
                cmd += " --build-number \"" + ip.BuildNumber + "\"";
            static const char* devices[] = { "universal", "iphone", "ipad" };
            static const char* orientations[] = { "landscape", "portrait", "all" };
            cmd += std::string(" --devices ") + devices[std::clamp(ip.TargetDevice, 0, 2)] + " --orientation " + orientations[std::clamp(ip.Orientation, 0, 2)];
            // Oyuncu Metal 3 / iOS 16 API'lerini kullanır: en düşük sürüm 16.0'dan küçük olamaz
            const std::string minIos = (!ip.MinimumVersion.empty() && std::atof(ip.MinimumVersion.c_str()) >= 16.0 && safe(ip.MinimumVersion)) ? ip.MinimumVersion : "16.0";
            cmd += " --min-ios " + minIos;
            const bool device = !ip.TeamID.empty();
            if (device)
            {
                if (!std::all_of(ip.TeamID.begin(), ip.TeamID.end(), [](char c) { return std::isalnum((unsigned char)c); }))
                    return fail("iOS Team ID \"" + ip.TeamID + "\" is not valid (10 letters and digits from the Apple Developer account).");
                cmd += " --team " + ip.TeamID;
            }
            else
                cmd += " --simulator";
            // ARKit kamera ister: kullanım metni yoksa iOS oturumu açarken uygulamayı kapatır (NSCameraUsageDescription zorunlu)
            std::string cameraUsage = ip.CameraUsage;
            if (cameraUsage.empty() && (o.Config.XR.ARKit || ip.RequiresARKit))
                cameraUsage = "The camera is used for augmented reality.";
            if (!cameraUsage.empty() && safe(cameraUsage))
                cmd += " --camera-usage \"" + cameraUsage + "\"";
            // Requires ARKit: yalnız ARKit'li cihazlara kurulur (App Store UIRequiredDeviceCapabilities arkit)
            if (ip.RequiresARKit)
                cmd += " --require-arkit";
            const fs::path icon = !o.Config.Player.Icon.empty() ? o.ProjectDir / o.Config.Player.Icon : root / "Resources" / "Logo" / "AppIcon" / "conqueror_256.png";
            if (fs::exists(icon, ec) && safe(icon.string()))
                cmd += " --icon \"" + icon.string() + "\"";
            if (o.RunAfterBuild)
                cmd += " --install --run";
            const int rc = RunCommand(cmd, log);
            if (rc != 0 || !fs::exists(app / "Info.plist", ec))
                return fail("iOS packaging failed (exit code " + std::to_string(rc) + "), see the log. Xcode with the iOS platform is required" +
                            std::string(device ? "; device builds also need the team's signing certificate and provisioning profile." : "."));
            fs::remove_all(dataDir, ec);   // geçici oyun klasörü: uygulamaya girdi
            report.Executable = app;
        }

        report.Success = true;
        report.Files = stats.Files;
        report.Bytes = stats.Bytes;
        report.Seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        if (log)
            log("Build succeeded: " + std::to_string(stats.Files) + " files, " + FormatBytes(stats.Bytes) + " in " +
                std::to_string((int)(report.Seconds * 1000.0)) + " ms -> " + report.Executable.string());
        step(1.0f, "Done");

        if (o.RunAfterBuild && !android && !ios)
        {
            // Web: yerel sunucu (Tools/Web/serve.py, COOP / COEP) + varsayılan tarayıcı
            std::string launchError;
            if (!Launch(web ? report.Executable : exe, &launchError) && log)
                log("Could not start the game: " + launchError);
        }
        return report;
    }
}
