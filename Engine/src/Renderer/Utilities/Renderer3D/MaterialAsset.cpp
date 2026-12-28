#include "Core/Assets/AssetGuid.h"
#include "MaterialAsset.h"
#include "Core/Utils/ImportActivity.h"
#include "Core/Utils/FileSystem.h"

#include <chrono>
#include "Material.h"
#include "Core/Serialization/SceneSerializer.h"
#include "Core/Project/Project.h"

#include "Core/Logging/Log.h"
#include "Renderer/ContentChanges.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_map>

namespace Conqueror
{
    namespace
    {
        struct Entry
        {
            std::shared_ptr<Material> Mat;
            std::filesystem::file_time_type Time{};
        };

        std::unordered_map<std::string, Entry>& Cache()
        {
            static auto* cache = new std::unordered_map<std::string, Entry>();   // GL resources: deliberately leaked
            return *cache;
        }

        std::string Key(const std::string& path)
        {
            const std::filesystem::path p = FileSystem::CanonicalPath(path);
            return (p.empty() ? std::filesystem::path(path).lexically_normal() : p).generic_string();
        }

        std::filesystem::file_time_type MTime(const std::string& path)
        {
            std::error_code ec;
            auto t = std::filesystem::last_write_time(path, ec);
            return ec ? std::filesystem::file_time_type{} : t;
        }

        bool ReadText(const std::string& path, std::string& out)
        {
            std::ifstream in(path, std::ios::binary);
            if (!in)
                return false;
            std::stringstream ss;
            ss << in.rdbuf();
            // 394: textures moved outside the editor are found by their IDs (AssetIds)
            out = AssetGuid::ResolveMoved(ss.str(), std::filesystem::path(path).filename().string());
            return true;
        }
    }

    namespace MaterialAsset
    {
        // Re-read the file over the existing object (all users see the new state)
        static bool ReloadInPlace(const std::string& key, Entry& entry)
        {
            std::string text;
            if (!ReadText(key, text))
                return false;
            Material fresh;
            std::string error;
            if (!FromYaml(text, fresh, &error))
            {
                CQ_CORE_WARN("Material '{0}' reload failed: {1}", key, error);
                return false;
            }
            fresh.Name = std::filesystem::path(key).stem().string();
            if ((fresh.GraphNodes.empty() || !fresh.GraphInitialized) && !fresh.LoadShaderFile())
                fresh.MaterialShader = nullptr;   // no graph / code shader: the default PBR
            *entry.Mat = fresh;
            return true;
        }

        // Refresh the variants whose parent changed (chain: a variant of a variant)
        static void RefreshVariantsOf(std::vector<std::string> changedKeys)
        {
            for (size_t i = 0; i < changedKeys.size() && i < 64; ++i)
                for (auto& [key, entry] : Cache())
                    if (!entry.Mat->ParentPath.empty() && Key(entry.Mat->ParentPath) == changedKeys[i] && ReloadInPlace(key, entry))
                        changedKeys.push_back(key);
        }

        bool IsMaterialFile(const std::string& path)
        {
            std::string ext = std::filesystem::path(path).extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
            return ext == Extension || ext == ".cqmatfunc";
        }

        std::shared_ptr<Material> Load(const std::string& path)
        {
            if (path.empty())
                return nullptr;
            const std::string key = Key(path);
            auto& cache = Cache();
            if (auto it = cache.find(key); it != cache.end())
                return it->second.Mat;

            const auto t0 = std::chrono::steady_clock::now();
            auto elapsed = [&]() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
            std::string text;
            if (!ReadText(path, text))
                return nullptr;
            auto mat = Material::CreateDefault();
            mat->Name = std::filesystem::path(path).stem().string();
            std::string error;
            if (!FromYaml(text, *mat, &error))
            {
                CQ_CORE_ERROR("Material '{0}' could not be read: {1}", path, error);
                ImportActivity::Add(path, "Material", elapsed(), false, error);
                return nullptr;
            }
            mat->Name = std::filesystem::path(path).stem().string();
            cache[key] = { mat, MTime(path) };
            ImportActivity::Add(path, "Material", elapsed(), true);
            return mat;
        }

        bool Save(const std::shared_ptr<Material>& material, const std::string& path)
        {
            if (!material || path.empty())
                return false;
            std::error_code ec;
            auto parent = std::filesystem::path(path).parent_path();
            if (!parent.empty())
                std::filesystem::create_directories(parent, ec);
            material->Name = std::filesystem::path(path).stem().string();
            {
                std::ofstream out(path, std::ios::binary | std::ios::trunc);
                if (!out)
                {
                    CQ_CORE_ERROR("Material '{0}' could not be written", path);
                    return false;
                }
                out << AssetGuid::WithTable(ToYaml(*material) + "\n");
            }
            Cache()[Key(path)] = { material, MTime(path) };
            RefreshVariantsOf({ Key(path) });
            return true;
        }

        std::shared_ptr<Material> Create(const std::string& path, const Material* from)
        {
            auto mat = Material::CreateDefault();
            if (from)
            {
                *mat = *from;
                mat->MaterialShader = from->MaterialShader;
            }
            if (!Save(mat, path))
                return nullptr;
            if (mat->GraphInitialized && !mat->GraphNodes.empty() && !from)
                mat->CompileShaderGraph();
            return mat;
        }

        std::string PathOf(const Material* material)
        {
            if (!material)
                return {};
            for (const auto& [key, entry] : Cache())
                if (entry.Mat.get() == material)
                    return key;
            return {};
        }

        void OnFileMoved(const std::string& from, const std::string& to)
        {
            auto& cache = Cache();
            const std::string a = Key(from), b = Key(to);
            std::vector<std::pair<std::string, Entry>> moved;
            for (auto it = cache.begin(); it != cache.end();)
            {
                // If a folder moved, the materials in it too
                if (it->first == a || it->first.rfind(a + "/", 0) == 0)
                {
                    moved.push_back({ b + it->first.substr(a.size()), it->second });
                    it = cache.erase(it);
                }
                else
                    ++it;
            }
            for (auto& [k, e] : moved)
                cache[k] = e;
            for (auto& [k, e] : cache)
                if (!e.Mat->ParentPath.empty())
                {
                    const std::string parent = Key(e.Mat->ParentPath);
                    if (parent == a || parent.rfind(a + "/", 0) == 0)
                    {
                        e.Mat->ParentPath = b + parent.substr(a.size());
                        Save(e.Mat, k);
                    }
                }
            for (auto& [k, e] : cache)
                e.Mat->Name = std::filesystem::path(k).stem().string();
        }

        // Kept once it is found: before a game is open its folder is not known yet
        static const std::string& PackagedMaterial(const char* file, std::string& path)
        {
            if (path.empty() || path.rfind("CQ:", 0) == 0)
                path = std::filesystem::path(SceneSerializer::ResolveAssetPath(std::string("CQ:Resources/Packages/Core/Materials/") + file)).lexically_normal().string();
            return path;
        }

        const std::string& DefaultGridPath()
        {
            static std::string path;
            return PackagedMaterial("Default Grid.cqmat", path);
        }

        std::shared_ptr<Material> DefaultGrid()
        {
            return Load(DefaultGridPath());
        }

        const std::string& DefaultGridWorldPath()
        {
            static std::string path;
            return PackagedMaterial("Default Grid World.cqmat", path);
        }

        std::shared_ptr<Material> DefaultGridWorld()
        {
            return Load(DefaultGridWorldPath());
        }

        bool IsReadOnly(const std::string& path)
        {
            if (path.empty())
                return false;
            static const std::string root =
                Key(std::filesystem::path(SceneSerializer::ResolveAssetPath("CQ:Resources/Packages")).string());
            const std::string k = Key(path);
            if (k.rfind(root + "/", 0) == 0)
                return true;
            // The project's Packages folder is read-only too (the same rule as the Content Browser)
            const std::filesystem::path project = Project::GetActiveProjectDirectory();
            if (project.empty())
                return false;
            const std::string pk = Key((project / "Packages").string());
            return k.rfind(pk + "/", 0) == 0;
        }

        int CheckFileChanges(int slice, int slices)
        {
            const auto mine = [&](const std::string& key) { return slices <= 1 || (int)(std::hash<std::string>{}(key) % (size_t)slices) == slice; };
            std::vector<std::string> changed;
            for (auto& [key, entry] : Cache())
            {
                if (!mine(key))
                    continue;
                std::error_code ec;
                const auto t = std::filesystem::last_write_time(key, ec);
                if (ec || t == entry.Time)   // (an error: deleted, the last loaded state stays)
                    continue;
                entry.Time = t;
                if (ReloadInPlace(key, entry))
                {
                    changed.push_back(key);
                    CQ_CORE_INFO("Material reloaded: {0}", key);
                }
            }
            // Recompile if the code shader (.cqsh) file changed (Unity: the materials update when the shader is saved)
            for (auto& [key, entry] : Cache())
                if (mine(key) && entry.Mat && !entry.Mat->ShaderPath.empty() && entry.Mat->MaterialShader && entry.Mat->MaterialShader->IsSourceModified())
                {
                    entry.Mat->LoadShaderFile();
                    ContentChanges::Note();
                }
            const int count = (int)changed.size();
            if (count)
            {
                RefreshVariantsOf(std::move(changed));
                ContentChanges::Note();
            }
            return count;
        }
    }
}
