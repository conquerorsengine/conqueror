#include "AssetBundleBuilder.h"

#include "Core/Assets/AssetBundle.h"
#include "Core/Logging/Log.h"
#include "Core/Project/Project.h"
#include "Core/Utils/FileSystem.h"

#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <set>

namespace Conqueror::Editor::AssetBundleBuilder
{
    namespace fs = std::filesystem;

    namespace
    {
        fs::path ProjectDir() { return Project::GetActive() ? Project::GetActiveProjectDirectory() : fs::path(); }
        fs::path AssignmentFile() { return ProjectDir() / "AssetBundles.yaml"; }

        std::string Relative(const std::string& path)
        {
            const fs::path project = ProjectDir();
            if (project.empty() || path.empty())
                return {};
            fs::path p(path);
            if (p.is_relative())
                p = project / p;
            const std::string rel = FileSystem::RelativePath(p.lexically_normal(), project).generic_string();
            return rel.rfind("..", 0) == 0 ? std::string() : rel;
        }

        // Bundle name: lower case, letters / digits / - _ . / (Unity converts the names to lower
        // case)
        std::string CleanName(const std::string& name)
        {
            std::string out;
            for (char c : name)
            {
                const unsigned char u = (unsigned char)c;
                if (std::isalnum(u) || c == '-' || c == '_' || c == '.' || c == '/')
                    out += (char)std::tolower(u);
                else if (c == ' ')
                    out += '_';
            }
            return out;
        }

        using Assignments = std::map<std::string, std::string>;

        // The assignments as they were read: the Inspector asks twice every frame. The file is looked at every quarter of a second and read when it
        // changed (a build asks from its own thread)
        struct Known
        {
            std::mutex Mutex;
            fs::path File;
            fs::file_time_type Time{};
            uintmax_t Size = 0;
            std::chrono::steady_clock::time_point Looked{};
            std::shared_ptr<const Assignments> Map;
        };
        Known& GetKnown()
        {
            static Known known;
            return known;
        }

        std::shared_ptr<const Assignments> Load()
        {
            const fs::path file = AssignmentFile();
            const auto now = std::chrono::steady_clock::now();
            Known& known = GetKnown();
            std::lock_guard lock(known.Mutex);
            if (known.Map && known.File == file && now - known.Looked < std::chrono::milliseconds(250))
                return known.Map;
            known.Looked = now;
            std::error_code none, ec;
            const fs::file_time_type time = fs::last_write_time(file, none);
            const uintmax_t size = none ? 0 : fs::file_size(file, ec);
            if (known.Map && known.File == file && !none && known.Time == time && known.Size == size)
                return known.Map;
            auto map = std::make_shared<Assignments>();
            if (!none)
                try
                {
                    YAML::Node root = YAML::LoadFile(file.string());
                    for (const auto& kv : root["AssetBundles"])
                        (*map)[kv.first.as<std::string>()] = kv.second.as<std::string>();
                }
                catch (...) {}
            known.File = file;
            known.Time = none ? fs::file_time_type{} : time;
            known.Size = size;
            known.Map = std::move(map);
            return known.Map;
        }

        void Save(const Assignments& map)
        {
            YAML::Emitter out;
            out << YAML::BeginMap << YAML::Key << "AssetBundles" << YAML::Value << YAML::BeginMap;
            for (const auto& [path, bundle] : map)
                out << YAML::Key << path << YAML::Value << bundle;
            out << YAML::EndMap << YAML::EndMap;
            std::ofstream(AssignmentFile(), std::ios::trunc) << out.c_str() << "\n";
            std::lock_guard lock(GetKnown().Mutex);
            GetKnown().Map = nullptr;
        }

        bool IsSidecar(const fs::path& p)
        {
            const std::string ext = p.extension().string();
            return ext == ".meta" || ext == ".cqsprite";
        }
    }

    std::string GetAssignedName(const std::string& assetPath)
    {
        const std::string rel = Relative(assetPath);
        const auto map = Load();
        auto it = map->find(rel);
        return it == map->end() ? std::string() : it->second;
    }

    std::string GetBundleName(const std::string& assetPath)
    {
        const auto map = Load();
        for (fs::path p = Relative(assetPath); !p.empty(); p = p.parent_path())
        {
            auto it = map->find(p.generic_string());
            if (it != map->end())
                return it->second;
            if (p == p.parent_path())
                break;
        }
        return {};
    }

    void SetBundleName(const std::string& assetPath, const std::string& bundle)
    {
        const std::string rel = Relative(assetPath);
        if (rel.empty())
            return;
        Assignments map = *Load();
        const std::string name = CleanName(bundle);
        if (name.empty())
            map.erase(rel);
        else
            map[rel] = name;
        Save(map);
    }

    std::vector<std::string> GetAllBundleNames()
    {
        std::set<std::string> names;
        const auto map = Load();
        for (const auto& [path, bundle] : *map)
            names.insert(bundle);
        return { names.begin(), names.end() };
    }

    std::vector<std::string> GetAssetsInBundle(const std::string& bundle)
    {
        std::set<std::string> files;
        const fs::path project = ProjectDir();
        std::error_code ec;
        const auto map = Load();
        for (const auto& [path, name] : *map)
        {
            if (name != bundle)
                continue;
            const fs::path full = project / path;
            if (fs::is_directory(full, ec))
            {
                for (fs::recursive_directory_iterator it(full, ec), end; !ec && it != end; it.increment(ec))
                    if (it->is_regular_file(ec) && !IsSidecar(it->path()))
                    {
                        const std::string rel = Relative(it->path().string());
                        // Nested assignment: a subfolder / file given to another bundle belongs to
                        // that one
                        if (GetBundleName(rel) == bundle)
                            files.insert(rel);
                    }
            }
            else if (fs::is_regular_file(full, ec))
                files.insert(path);
        }
        return { files.begin(), files.end() };
    }

    bool IsInAnyBundle(const std::string& relativePath)
    {
        return !GetBundleName(relativePath).empty();
    }

    Result Build(const std::string& platform, const DependencyFn& dependencies)
    {
        Result result;
        const fs::path project = ProjectDir();
        if (project.empty())
        {
            result.Error = "No project is open.";
            return result;
        }
        const std::vector<std::string> names = GetAllBundleNames();
        if (names.empty())
        {
            result.Error = "No asset has an AssetBundle name (Inspector > AssetBundle).";
            return result;
        }
        // The owner of the explicit assignments
        std::map<std::string, std::string> owner;
        std::map<std::string, std::vector<std::string>> explicitFiles;
        for (const auto& name : names)
            for (const auto& f : GetAssetsInBundle(name))
            {
                owner[f] = name;
                explicitFiles[name].push_back(f);
            }
        const fs::path outDir = project / "AssetBundles" / platform;
        std::error_code ec;
        fs::create_directories(outDir, ec);
        YAML::Emitter manifest;
        manifest << YAML::BeginMap << YAML::Key << "AssetBundleManifest" << YAML::Value << YAML::BeginMap;
        manifest << YAML::Key << "Platform" << YAML::Value << platform;
        manifest << YAML::Key << "Bundles" << YAML::Value << YAML::BeginSeq;
        std::set<std::string> written;
        for (const auto& name : names)
        {
            std::set<std::string> files(explicitFiles[name].begin(), explicitFiles[name].end());
            std::set<std::string> bundleDeps;
            // Dependencies: those in other bundles are bundle dependencies, unowned ones go into
            // this bundle (implicit)
            if (dependencies)
                for (const auto& f : explicitFiles[name])
                    for (const auto& dep : dependencies(project / f))
                    {
                        const std::string rel = Relative(dep.string());
                        if (rel.empty() || rel.rfind("Assets/", 0) != 0 || IsSidecar(dep))
                            continue;
                        auto it = owner.find(rel);
                        if (it != owner.end() && it->second != name)
                            bundleDeps.insert(it->second);
                        else if (it == owner.end())
                            files.insert(rel);
                    }
            std::vector<std::pair<std::string, std::string>> entries;
            for (const auto& f : files)
            {
                entries.push_back({ f, (project / f).string() });
                // Import settings and slices next to the file
                for (const char* sidecar : { ".meta", ".cqsprite" })
                    if (fs::exists(project / (f + sidecar), ec))
                        entries.push_back({ f + sidecar, (project / (f + sidecar)).string() });
            }
            const fs::path file = outDir / (name + AssetBundles::Extension);
            fs::create_directories(file.parent_path(), ec);
            std::string error;
            if (!AssetBundles::Write(file.string(), entries, &error))
            {
                result.Error = name + ": " + error;
                return result;
            }
            written.insert(fs::path(file).lexically_normal().string());
            manifest << YAML::BeginMap;
            manifest << YAML::Key << "Name" << YAML::Value << name;
            manifest << YAML::Key << "File" << YAML::Value << fs::relative(file, outDir, ec).generic_string();
            char crc[16];
            std::snprintf(crc, sizeof(crc), "%08x", AssetBundles::FileCrc(file.string()));
            manifest << YAML::Key << "CRC" << YAML::Value << crc;
            manifest << YAML::Key << "Assets" << YAML::Value << YAML::BeginSeq;
            for (const auto& f : files) manifest << f;
            manifest << YAML::EndSeq;
            manifest << YAML::Key << "Dependencies" << YAML::Value << YAML::BeginSeq;
            for (const auto& d : bundleDeps) manifest << d;
            manifest << YAML::EndSeq;
            manifest << YAML::EndMap;
            ++result.Bundles;
            result.Files += (int)files.size();
        }
        manifest << YAML::EndSeq << YAML::EndMap << YAML::EndMap;
        std::ofstream(outDir / (platform + ".manifest"), std::ios::trunc) << manifest.c_str() << "\n";
        // Old bundles no longer assigned (only the .cqbundle files in this folder)
        for (fs::recursive_directory_iterator it(outDir, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_regular_file(ec) && it->path().extension() == AssetBundles::Extension &&
                !written.count(it->path().lexically_normal().string()))
                fs::remove(it->path(), ec);
        result.Ok = true;
        result.OutputDir = outDir.string();
        CQ_CORE_INFO("[AssetBundles] Built {0} bundle(s), {1} asset(s) -> {2}", result.Bundles, result.Files, outDir.string());
        return result;
    }
}
