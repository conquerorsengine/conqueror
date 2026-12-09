#include "AssetGuid.h"

#include "Core/Project/Project.h"
#include "Core/Serialization/SceneSerializer.h"

#include <yaml-cpp/yaml.h>

#include <chrono>
#include <fstream>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <sstream>
#include <unordered_map>

namespace Conqueror::AssetGuid
{
    namespace fs = std::filesystem;

    namespace
    {
        std::mutex s_Mutex;
        // .meta path -> (write time, ID): so that hundreds of .meta files are not read every time the scene is saved (the
        // dirty check included)
        std::unordered_map<std::string, std::pair<fs::file_time_type, std::string>> s_ReadCache;
        // ID -> asset paths (project scan)
        std::unordered_map<std::string, std::vector<fs::path>> s_Index;
        fs::path s_IndexRoot;
        thread_local bool s_CreateEnabled = true;

        std::string ReadText(const fs::path& path)
        {
            std::ifstream in(path, std::ios::binary);
            if (!in)
                return {};
            std::stringstream ss;
            ss << in.rdbuf();
            return ss.str();
        }

        bool WriteText(const fs::path& path, const std::string& text)
        {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            if (!out)
                return false;
            out << text;
            return out.good();
        }

        // The "Guid: <value>" line (in the root mapping, at the start of a line)
        std::string GuidInText(const std::string& text)
        {
            for (size_t pos = 0; pos < text.size();)
            {
                size_t end = text.find('\n', pos);
                if (end == std::string::npos)
                    end = text.size();
                if (text.compare(pos, 5, "Guid:") == 0)
                {
                    std::string v = text.substr(pos + 5, end - pos - 5);
                    v.erase(0, v.find_first_not_of(" \t\"'"));
                    while (!v.empty() && (v.back() == '\r' || v.back() == ' ' || v.back() == '"' || v.back() == '\''))
                        v.pop_back();
                    return v;
                }
                pos = end + 1;
            }
            return {};
        }

        // Insert the ID line after the leading comment lines (or replace the existing one)
        std::string WithGuid(const std::string& text, const std::string& guid)
        {
            const std::string line = "Guid: " + guid + "\n";
            std::string out;
            bool replaced = false;
            for (size_t pos = 0; pos < text.size();)
            {
                size_t end = text.find('\n', pos);
                const size_t next = end == std::string::npos ? text.size() : end + 1;
                if (text.compare(pos, 5, "Guid:") == 0)
                {
                    if (!replaced)
                        out += line;
                    replaced = true;
                }
                else
                    out.append(text, pos, next - pos);
                pos = next;
            }
            if (replaced)
                return out;
            size_t insert = 0;
            while (insert < text.size() && text[insert] == '#')
            {
                const size_t end = text.find('\n', insert);
                insert = end == std::string::npos ? text.size() : end + 1;
            }
            std::string result = text.substr(0, insert);
            if (!result.empty() && result.back() != '\n')
                result += '\n';
            return result + line + text.substr(insert);
        }

        std::string NewGuid()
        {
            static std::mt19937_64 s_Rng = [] {
                std::random_device rd;
                std::seed_seq seed{ rd(), rd(), rd(), rd(), (unsigned)std::chrono::steady_clock::now().time_since_epoch().count() };
                return std::mt19937_64(seed);
            }();
            char buf[33];
            snprintf(buf, sizeof(buf), "%016llx%016llx", (unsigned long long)s_Rng(), (unsigned long long)s_Rng());
            return buf;
        }

        fs::path MetaOf(const fs::path& asset) { return fs::path(asset.string() + ".meta"); }

        void BuildIndex(const fs::path& root)
        {
            s_Index.clear();
            s_IndexRoot = root;
            std::error_code ec;
            if (root.empty() || !fs::is_directory(root, ec))
                return;
            for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec))
            {
                if (ec)
                    break;
                if (!it->is_regular_file(ec) || it->path().extension() != ".meta")
                    continue;
                const std::string guid = GuidInText(ReadText(it->path()));
                if (guid.empty())
                    continue;
                std::string asset = it->path().string();
                asset.resize(asset.size() - 5);
                s_Index[guid].push_back(fs::path(asset));
            }
        }
    }

    void SetCreateEnabled(bool enabled) { s_CreateEnabled = enabled; }
    bool CreateEnabled() { return s_CreateEnabled; }

    std::string Read(const fs::path& asset)
    {
        const fs::path meta = MetaOf(asset);
        std::error_code ec;
        const auto time = fs::last_write_time(meta, ec);
        if (ec)
            return {};
        std::lock_guard<std::mutex> lock(s_Mutex);
        auto it = s_ReadCache.find(meta.string());
        if (it != s_ReadCache.end() && it->second.first == time)
            return it->second.second;
        std::string guid = GuidInText(ReadText(meta));
        s_ReadCache[meta.string()] = { time, guid };
        return guid;
    }

    std::string Ensure(const fs::path& asset)
    {
        std::error_code ec;
        if (!fs::is_regular_file(asset, ec))
            return {};
        if (std::string guid = Read(asset); !guid.empty())
            return guid;
        const fs::path meta = MetaOf(asset);
        const std::string guid = NewGuid();
        const std::string text = fs::exists(meta, ec) ? WithGuid(ReadText(meta), guid) : "# Conqueror's Engine - asset id (keep this file next to the asset)\nGuid: " + guid + "\n";
        if (!WriteText(meta, text))
            return {};
        std::lock_guard<std::mutex> lock(s_Mutex);
        s_ReadCache[meta.string()] = { fs::last_write_time(meta, ec), guid };
        if (!s_IndexRoot.empty())
            s_Index[guid].push_back(asset);
        return guid;
    }

    void Regenerate(const fs::path& assetOrFolder)
    {
        std::error_code ec;
        std::vector<fs::path> metas;
        if (fs::is_directory(assetOrFolder, ec))
        {
            for (fs::recursive_directory_iterator it(assetOrFolder, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec))
                if (!ec && it->is_regular_file(ec) && it->path().extension() == ".meta")
                    metas.push_back(it->path());
        }
        else
            metas.push_back(MetaOf(assetOrFolder));
        for (const auto& meta : metas)
        {
            const std::string text = ReadText(meta);
            if (GuidInText(text).empty())
                continue;
            const std::string guid = NewGuid();
            if (WriteText(meta, WithGuid(text, guid)))
            {
                std::lock_guard<std::mutex> lock(s_Mutex);
                s_ReadCache[meta.string()] = { fs::last_write_time(meta, ec), guid };
                if (!s_IndexRoot.empty())
                {
                    std::string asset = meta.string();
                    asset.resize(asset.size() - 5);
                    s_Index[guid].push_back(fs::path(asset));
                }
            }
        }
    }

    fs::path Find(const std::string& guid, const std::string& preferredName)
    {
        if (guid.empty() || !Project::GetActive())
            return {};
        const fs::path root = Project::GetAssetDirectory();
        std::lock_guard<std::mutex> lock(s_Mutex);
        std::error_code ec;
        auto lookup = [&]() -> fs::path {
            auto it = s_Index.find(guid);
            if (it == s_Index.end())
                return {};
            std::vector<fs::path> alive;
            for (const auto& p : it->second)
                if (fs::is_regular_file(p, ec) && GuidInText(ReadText(MetaOf(p))) == guid && std::find(alive.begin(), alive.end(), p) == alive.end())
                    alive.push_back(p);
            if (alive.empty())
                return {};
            if (alive.size() > 1)
            {
                CQ_CORE_WARN("[Assets] {0} assets share the id {1} (copied together with their .meta outside the editor); using {2}", alive.size(), guid,
                             alive.front().string());
                for (const auto& p : alive)
                    if (!preferredName.empty() && p.filename().string() == preferredName)
                        return p;
            }
            return alive.front();
        };
        if (s_IndexRoot == root)
            if (fs::path found = lookup(); !found.empty())
                return found;
        BuildIndex(root);
        return lookup();
    }

    std::string KeepGuid(const std::string& metaPath, const std::string& newMetaText)
    {
        const std::string guid = GuidInText(ReadText(metaPath));
        if (guid.empty() || !GuidInText(newMetaText).empty())
            return newMetaText;
        return WithGuid(newMetaText, guid);
    }

    std::vector<std::pair<std::string, std::string>> MakeTable(const std::string& yamlText)
    {
        std::vector<std::pair<std::string, std::string>> table;
        if (!Project::GetActive())
            return table;
        const fs::path projectDir = Project::GetActiveProjectDirectory();
        if (projectDir.empty())
            return table;
        std::set<std::string> paths;
        const std::string prefix = "Assets/";
        for (size_t pos = 0; (pos = yamlText.find(prefix, pos)) != std::string::npos; pos += prefix.size())
        {
            const char before = pos == 0 ? '\n' : yamlText[pos - 1];
            if (before != ' ' && before != '"' && before != '\'' && before != '[' && before != ',' && before != '\n')
                continue;
            size_t end = pos;
            if (before == '"' || before == '\'')
                end = yamlText.find(before, pos);
            else
                while (end < yamlText.size() && yamlText[end] != '\n' && yamlText[end] != '\r' && yamlText[end] != ',' && yamlText[end] != ']' &&
                       yamlText[end] != '}')
                    ++end;
            if (end == std::string::npos)
                continue;
            std::string path = yamlText.substr(pos, end - pos);
            while (!path.empty() && path.back() == ' ')
                path.pop_back();
            if (path.size() > prefix.size())
                paths.insert(path);
        }
        std::error_code ec;
        for (const auto& path : paths)
        {
            const fs::path abs = projectDir / path;
            if (!fs::is_regular_file(abs, ec) || abs.extension() == ".meta")
                continue;
            if (std::string guid = s_CreateEnabled ? Ensure(abs) : Read(abs); !guid.empty())
                table.push_back({ path, guid });
        }
        return table;
    }

    std::string WithTable(const std::string& yamlText)
    {
        if (yamlText.find("\nAssetIds:") != std::string::npos || yamlText.rfind("AssetIds:", 0) == 0)
            return yamlText;
        const auto table = MakeTable(yamlText);
        if (table.empty())
            return yamlText;
        YAML::Emitter out;
        out << YAML::BeginMap << YAML::Key << "AssetIds" << YAML::Value << YAML::BeginMap;
        for (const auto& [path, guid] : table)
            out << YAML::Key << path << YAML::Value << guid;
        out << YAML::EndMap << YAML::EndMap;
        std::string text = yamlText;
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
            text.pop_back();
        return text + "\n" + out.c_str() + "\n";
    }

    std::string ResolveMoved(const std::string& yamlText, const std::string& what)
    {
        // The table is the root mapping's "AssetIds:" key; only that section is parsed (so a large scene is not
        // parsed twice)
        size_t start = yamlText.rfind("\nAssetIds:");
        if (start == std::string::npos)
            return yamlText;
        ++start;
        size_t end = start;
        for (;;)
        {
            end = yamlText.find('\n', end);
            if (end == std::string::npos)
            {
                end = yamlText.size();
                break;
            }
            ++end;
            if (end < yamlText.size() && yamlText[end] != ' ' && yamlText[end] != '\n' && yamlText[end] != '\r')
                break;
        }
        if (!Project::GetActive())
            return yamlText;
        const fs::path projectDir = Project::GetActiveProjectDirectory();
        std::vector<std::pair<std::string, std::string>> entries;
        try
        {
            YAML::Node table = YAML::Load(yamlText.substr(start, end - start))["AssetIds"];
            if (!table || !table.IsMap())
                return yamlText;
            for (auto it = table.begin(); it != table.end(); ++it)
                entries.push_back({ it->first.as<std::string>(), it->second.as<std::string>() });
        }
        catch (const std::exception& e)
        {
            CQ_CORE_WARN("{0}: unreadable asset id table ({1})", what, e.what());
            return yamlText;
        }
        std::string text = yamlText;
        std::error_code ec;
        for (const auto& [path, guid] : entries)
        {
            if (fs::exists(projectDir / path, ec))
                continue;
            const fs::path found = Find(guid, fs::path(path).filename().string());
            if (found.empty())
            {
                CQ_CORE_WARN("{0}: {1} is missing (no asset with its id {2} in the project)", what, path, guid);
                continue;
            }
            const std::string newRel = fs::relative(found, projectDir, ec).generic_string();
            if (newRel.empty() || newRel.rfind("..", 0) == 0)
                continue;
            text = SceneSerializer::ReplaceAssetPath(text, path, newRel);
            CQ_CORE_WARN("{0}: {1} was moved outside the editor; found by its id at {2} (saving the file stores the new path)", what, path, newRel);
        }
        return text;
    }
}
