#include "Core/Assets/AssetGuid.h"
#include "PrefabSerializer.h"
#include "SceneSerializer.h"
#include "Scene/Components.h"
#include "Core/Project/Project.h"
#include "Core/Logging/Log.h"

#include "Core/Math/Math.h"

#include <yaml-cpp/yaml.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Conqueror
{
    namespace
    {
        namespace fs = std::filesystem;

        // ------------------------------------------------------------------ Prefab Variant
        // The variant file keeps only the differences from the base (Unity Prefab Variant):
        //   PrefabVariant:
        //     Base: Assets/Prefabs/Enemy.cqprefab
        //     Overrides: [ { Key: "Enemy/Body", Components: { MeshRendererComponent: {...} }, Removed: [..] } ]
        //     Added: [ { ParentKey: "Enemy", Entity: <entity node> } ]   (the added subtrees; the parents inside them Parent: UUID)
        //     RemovedEntities: [ "Enemy/Sparkle" ]
        // Entities are matched by their name path in the hierarchy ("Root/Child", siblings with the same name "Name#2").
        // Loading: the base (which may be a variant too) is expanded into full YAML, the differences are applied.

        bool IsVariantFile(const fs::path& path)
        {
            std::ifstream f(path);
            std::string line;
            while (std::getline(f, line))
            {
                if (line.empty() || line[0] == '#')
                    continue;
                return line.rfind("PrefabVariant:", 0) == 0;
            }
            return false;
        }

        fs::path ResolveIn(const std::string& p);

        // Entity keys: UUID -> "Root/Child#n"
        struct KeyIndex
        {
            std::map<uint64_t, std::string> KeyOf;
            std::map<std::string, uint64_t> IdOf;
            std::map<uint64_t, uint64_t> ParentOf;
            std::map<uint64_t, std::vector<uint64_t>> ChildrenOf;
            std::vector<uint64_t> Order;   // Entities order
        };

        KeyIndex BuildKeys(const YAML::Node& doc)
        {
            KeyIndex k;
            std::map<uint64_t, std::string> tag;
            if (doc["Entities"])
                for (const auto& e : doc["Entities"])
                {
                    const uint64_t id = e["Entity"].as<uint64_t>();
                    k.Order.push_back(id);
                    tag[id] = e["TagComponent"] && e["TagComponent"]["Tag"] ? e["TagComponent"]["Tag"].as<std::string>() : std::string("Entity");
                }
            if (doc["Hierarchy"])
                for (const auto& r : doc["Hierarchy"])
                {
                    const uint64_t c = r["Child"].as<uint64_t>(), par = r["Parent"].as<uint64_t>();
                    k.ParentOf[c] = par;
                    k.ChildrenOf[par].push_back(c);
                }
            std::function<void(uint64_t, const std::string&)> walk = [&](uint64_t id, const std::string& prefix) {
                std::map<std::string, int> seen;
                for (uint64_t c : k.ChildrenOf[id])
                {
                    const std::string& t = tag[c];
                    const int n = ++seen[t];
                    const std::string key = prefix + "/" + (n > 1 ? t + "#" + std::to_string(n) : t);
                    k.KeyOf[c] = key;
                    k.IdOf[key] = c;
                    walk(c, key);
                }
            };
            // The prefab's single root is "." independent of its name (a variant root may be
            // renamed)
            std::map<std::string, int> seenRoot;
            bool firstRoot = true;
            for (uint64_t id : k.Order)
                if (!k.ParentOf.count(id))
                {
                    const std::string& t = tag[id];
                    const int n = ++seenRoot[t];
                    const std::string key = firstRoot ? std::string(".") : (n > 1 ? t + "#" + std::to_string(n) : t);
                    firstRoot = false;
                    k.KeyOf[id] = key;
                    k.IdOf[key] = id;
                    walk(id, key);
                }
            return k;
        }

        // Replace the UUID values in the node by the mapping (entity references)
        void RemapIds(YAML::Node node, const std::map<uint64_t, uint64_t>& map)
        {
            if (map.empty())
                return;
            if (node.IsScalar())
            {
                try
                {
                    const std::string str = node.Scalar();
                    if (!str.empty() && std::all_of(str.begin(), str.end(), [](char c) { return c >= '0' && c <= '9'; }) && str.size() >= 6)
                        if (auto it = map.find(std::stoull(str)); it != map.end())
                            node = it->second;
                }
                catch (...) {}
                return;
            }
            if (node.IsSequence())
                for (size_t i = 0; i < node.size(); ++i)
                    RemapIds(node[i], map);
            else if (node.IsMap())
                for (auto it = node.begin(); it != node.end(); ++it)
                    RemapIds(it->second, map);
        }

        std::string LoadResolvedText(const fs::path& path, int depth = 0);
        // The variant file itself (before the base is resolved); a base prefab moved outside the editor is found by its
        // ID (394)
        YAML::Node LoadVariantYaml(const fs::path& path)
        {
            std::ifstream f(path, std::ios::binary);
            std::stringstream ss;
            ss << f.rdbuf();
            return YAML::Load(AssetGuid::ResolveMoved(ss.str(), path.filename().string()));
        }

        // Expand the variant file into full scene YAML text
        std::string ExpandVariant(const YAML::Node& v, int depth)
        {
            const fs::path basePath = ResolveIn(v["Base"].as<std::string>());
            const std::string baseText = LoadResolvedText(basePath, depth + 1);
            if (baseText.empty())
                return {};
            YAML::Node doc = YAML::Load(baseText);
            KeyIndex keys = BuildKeys(doc);

            // Deleted entities (with their subtrees)
            std::set<uint64_t> removed;
            if (v["RemovedEntities"])
                for (const auto& r : v["RemovedEntities"])
                    if (auto it = keys.IdOf.find(r.as<std::string>()); it != keys.IdOf.end())
                    {
                        std::function<void(uint64_t)> mark = [&](uint64_t id) {
                            removed.insert(id);
                            for (uint64_t c : keys.ChildrenOf[id])
                                mark(c);
                        };
                        mark(it->second);
                    }

            // Component differences
            std::map<uint64_t, YAML::Node> byId;
            YAML::Node entities = YAML::Node(YAML::NodeType::Sequence);
            for (const auto& e : doc["Entities"])
            {
                const uint64_t id = e["Entity"].as<uint64_t>();
                if (removed.count(id))
                    continue;
                YAML::Node copy = YAML::Clone(e);
                byId[id] = copy;
                entities.push_back(copy);
            }
            if (v["Overrides"])
                for (const auto& o : v["Overrides"])
                {
                    auto it = keys.IdOf.find(o["Key"].as<std::string>());
                    if (it == keys.IdOf.end() || !byId.count(it->second))
                        continue;
                    YAML::Node target = byId[it->second];
                    if (o["Components"])
                        for (auto c = o["Components"].begin(); c != o["Components"].end(); ++c)
                            target[c->first.as<std::string>()] = YAML::Clone(c->second);
                    if (o["Removed"])
                        for (const auto& r : o["Removed"])
                            target.remove(r.as<std::string>());
                }

            // The hierarchy (without the deleted ones) + the added subtrees
            YAML::Node hierarchy = YAML::Node(YAML::NodeType::Sequence);
            if (doc["Hierarchy"])
                for (const auto& r : doc["Hierarchy"])
                    if (!removed.count(r["Child"].as<uint64_t>()) && !removed.count(r["Parent"].as<uint64_t>()))
                        hierarchy.push_back(YAML::Clone(r));
            if (v["Added"])
                for (const auto& a : v["Added"])
                {
                    YAML::Node ent = YAML::Clone(a["Entity"]);
                    entities.push_back(ent);
                    const uint64_t id = ent["Entity"].as<uint64_t>();
                    uint64_t parent = 0;
                    if (a["ParentKey"])
                    {
                        if (auto it = keys.IdOf.find(a["ParentKey"].as<std::string>()); it != keys.IdOf.end())
                            parent = it->second;
                    }
                    else if (a["Parent"])
                        parent = a["Parent"].as<uint64_t>();
                    if (parent)
                    {
                        YAML::Node r;
                        r["Child"] = id;
                        r["Parent"] = parent;
                        hierarchy.push_back(r);
                    }
                }
            doc["Entities"] = entities;
            doc["Hierarchy"] = hierarchy;
            YAML::Emitter out;
            out << doc;
            return out.c_str();
        }

        std::string LoadResolvedText(const fs::path& path, int depth)
        {
            if (depth > 16)
            {
                CQ_CORE_ERROR("[Prefab] Variant chain too deep (cycle?): {0}", path.string());
                return {};
            }
            std::ifstream f(path, std::ios::binary);
            if (!f)
                return {};
            std::stringstream ss;
            ss << f.rdbuf();
            // 394: assets moved outside the editor are found by their IDs
            std::string text = AssetGuid::ResolveMoved(ss.str(), path.filename().string());
            if (!IsVariantFile(path))
                return text;
            try
            {
                YAML::Node root = YAML::Load(text);
                return ExpandVariant(root["PrefabVariant"], depth);
            }
            catch (const std::exception& e)
            {
                CQ_CORE_ERROR("[Prefab] Variant {0} could not be read: {1}", path.string(), e.what());
                return {};
            }
        }

        // The difference of two full subtree YAMLs (matched by the name path in the hierarchy, the
        // UUIDs converted to the base's)
        struct PrefabDiff
        {
            YAML::Node Overrides = YAML::Node(YAML::NodeType::Sequence);
            YAML::Node Added = YAML::Node(YAML::NodeType::Sequence);
            YAML::Node RemovedEntities = YAML::Node(YAML::NodeType::Sequence);
            bool Empty() const { return Overrides.size() == 0 && Added.size() == 0 && RemovedEntities.size() == 0; }
        };

        PrefabDiff DiffDocuments(YAML::Node base, YAML::Node full)
        {
            PrefabDiff diff;
            KeyIndex bk = BuildKeys(base), fk = BuildKeys(full);

            // The UUIDs of the matched entities are converted to the base's (so the references point at the
            // base's IDs)
            std::map<uint64_t, uint64_t> toBase;
            for (const auto& [id, key] : fk.KeyOf)
                if (auto it = bk.IdOf.find(key); it != bk.IdOf.end())
                    toBase[id] = it->second;

            std::map<uint64_t, YAML::Node> baseById, fullById;
            for (YAML::Node e : base["Entities"]) baseById[e["Entity"].as<uint64_t>()] = e;
            for (YAML::Node e : full["Entities"]) fullById[e["Entity"].as<uint64_t>()] = e;

            for (uint64_t id : fk.Order)
            {
                auto mt = toBase.find(id);
                if (mt == toBase.end())
                    continue;
                YAML::Node mine = YAML::Clone(fullById[id]);
                RemapIds(mine, toBase);
                const YAML::Node& theirs = baseById[mt->second];
                YAML::Node comps = YAML::Node(YAML::NodeType::Map);
                YAML::Node removedComps = YAML::Node(YAML::NodeType::Sequence);
                for (auto c = mine.begin(); c != mine.end(); ++c)
                {
                    const std::string name = c->first.as<std::string>();
                    if (name == "Entity")
                        continue;
                    if (!theirs[name] || YAML::Dump(theirs[name]) != YAML::Dump(c->second))
                        comps[name] = c->second;
                }
                for (auto c = theirs.begin(); c != theirs.end(); ++c)
                {
                    const std::string name = c->first.as<std::string>();
                    if (name != "Entity" && !mine[name])
                        removedComps.push_back(name);
                }
                if (comps.size() == 0 && removedComps.size() == 0)
                    continue;
                YAML::Node o;
                o["Key"] = fk.KeyOf[id];
                if (comps.size()) o["Components"] = comps;
                if (removedComps.size()) o["Removed"] = removedComps;
                diff.Overrides.push_back(o);
            }

            for (uint64_t id : fk.Order)
            {
                if (toBase.count(id))
                    continue;
                YAML::Node a;
                YAML::Node ent = YAML::Clone(fullById[id]);
                RemapIds(ent, toBase);
                ent["Entity"] = id;
                a["Entity"] = ent;
                if (auto pt = fk.ParentOf.find(id); pt != fk.ParentOf.end())
                {
                    if (auto bt = toBase.find(pt->second); bt != toBase.end())
                        a["ParentKey"] = bk.KeyOf[bt->second];
                    else
                        a["Parent"] = pt->second;
                }
                diff.Added.push_back(a);
            }

            for (const auto& [key, id] : bk.IdOf)
                if (!fk.IdOf.count(key))
                {
                    // Only the topmost deleted one (if its parent stays)
                    auto pt = bk.ParentOf.find(id);
                    if (pt == bk.ParentOf.end() || fk.IdOf.count(bk.KeyOf[pt->second]))
                        diff.RemovedEntities.push_back(key);
                }
            return diff;
        }

        // Produce the difference from the base from a full subtree YAML (the desired state of the
        // variant)
        std::string MakeVariantText(const std::string& baseRef, const std::string& fullText)
        {
            const fs::path basePath = ResolveIn(baseRef);
            const PrefabDiff diff = DiffDocuments(YAML::Load(LoadResolvedText(basePath)), YAML::Load(fullText));
            YAML::Emitter out;
            out << YAML::BeginMap << YAML::Key << "PrefabVariant" << YAML::Value << YAML::BeginMap;
            out << YAML::Key << "Base" << YAML::Value << baseRef;
            out << YAML::Key << "Overrides" << YAML::Value << diff.Overrides;
            out << YAML::Key << "Added" << YAML::Value << diff.Added;
            out << YAML::Key << "RemovedEntities" << YAML::Value << diff.RemovedEntities;
            out << YAML::EndMap << YAML::EndMap;
            return std::string(out.c_str()) + "\n";
        }

        // The modification time of the variant chain (itself + its bases): the cache is invalid
        // when the base changes
        fs::file_time_type ChainTime(const fs::path& path, int depth = 0)
        {
            std::error_code ec;
            auto t = fs::last_write_time(path, ec);
            if (depth < 16 && IsVariantFile(path))
            {
                try
                {
                    YAML::Node root = LoadVariantYaml(path);
                    if (root["PrefabVariant"] && root["PrefabVariant"]["Base"])
                        t = std::max(t, ChainTime(ResolveIn(root["PrefabVariant"]["Base"].as<std::string>()), depth + 1));
                }
                catch (...) {}
            }
            return t;
        }

        // Cached template: a single-root scene loaded from the prefab file
        struct PrefabTemplate
        {
            std::shared_ptr<Scene> TemplateScene;
            entt::entity Root = entt::null;
            fs::file_time_type Time;
        };

        std::unordered_map<std::string, PrefabTemplate>& Templates()
        {
            static std::unordered_map<std::string, PrefabTemplate> s_Templates;
            return s_Templates;
        }

        PrefabTemplate* LoadTemplate(const fs::path& path)
        {
            std::error_code ec;
            if (!fs::exists(path, ec))
            {
                CQ_CORE_ERROR("[Prefab] Not found: {0}", path.string());
                return nullptr;
            }
            auto time = ChainTime(path);
            const std::string key = fs::weakly_canonical(path, ec).string();
            auto& cache = Templates();
            auto it = cache.find(key);
            if (it != cache.end() && it->second.Time == time && it->second.TemplateScene)
                return &it->second;

            PrefabTemplate t;
            t.TemplateScene = std::make_shared<Scene>();
            t.Time = time;
            SceneSerializer serializer(t.TemplateScene);
            std::istringstream text(LoadResolvedText(path));
            if (!serializer.DeserializeFromStream(text))
            {
                CQ_CORE_ERROR("[Prefab] Failed to load {0}", path.string());
                return nullptr;
            }
            t.TemplateScene->m_Registry.view<IDComponent>().each([&](auto e, auto&) {
                if (t.Root == entt::null && !Entity{ e, t.TemplateScene.get() }.GetParent())
                    t.Root = e;
            });
            if (t.Root == entt::null)
            {
                CQ_CORE_ERROR("[Prefab] {0} contains no entities", path.string());
                return nullptr;
            }
            cache[key] = std::move(t);
            return &cache[key];
        }

        void MarkInstance(Entity root, const std::string& prefabPath)
        {
            if (!root.HasComponent<PrefabInstanceComponent>())
                root.AddComponent<PrefabInstanceComponent>();
            root.GetComponent<PrefabInstanceComponent>().Prefab = prefabPath;
        }
    }

    bool PrefabSerializer::IsPrefabPath(const std::string& path)
    {
        return fs::path(path).extension() == Extension;
    }

    fs::path PrefabSerializer::Resolve(const std::string& path)
    {
        fs::path p(SceneSerializer::ResolveAssetPath(path));
        if (p.is_absolute())
            return p;
        std::error_code ec;
        fs::path projectDir = Project::GetActiveProjectDirectory();
        if (!projectDir.empty())
        {
            if (fs::exists(projectDir / p, ec))
                return projectDir / p;
            if (fs::exists(projectDir / "Assets" / p, ec))
                return projectDir / "Assets" / p;
        }
        if (fs::exists(p, ec))
            return fs::absolute(p, ec);
        // Not there yet (e.g. about to be saved): project-relative
        return projectDir.empty() ? fs::absolute(p, ec) : projectDir / p;
    }

    namespace
    {
        fs::path ResolveIn(const std::string& p) { return PrefabSerializer::Resolve(p); }
    }

    bool PrefabSerializer::IsVariant(const std::filesystem::path& path)
    {
        return IsVariantFile(path);
    }

    std::string PrefabSerializer::GetVariantBase(const std::filesystem::path& path)
    {
        if (!IsVariantFile(path))
            return {};
        try
        {
            YAML::Node root = LoadVariantYaml(path);
            return root["PrefabVariant"]["Base"].as<std::string>();
        }
        catch (...) { return {}; }
    }

    bool PrefabSerializer::CreateVariant(const std::filesystem::path& basePath, const std::filesystem::path& variantPath)
    {
        std::error_code ec;
        if (!fs::exists(basePath, ec))
            return false;
        std::ofstream f(variantPath, std::ios::binary);
        if (!f)
            return false;
        f << "PrefabVariant:\n  Base: " << ToProjectPath(basePath) << "\n  Overrides: []\n  Added: []\n  RemovedEntities: []\n";
        CQ_CORE_INFO("[Prefab] Created variant {0} of {1}", variantPath.filename().string(), basePath.filename().string());
        return true;
    }

    std::string PrefabSerializer::ToProjectPath(const fs::path& path)
    {
        std::error_code ec;
        fs::path abs = fs::weakly_canonical(fs::absolute(path, ec), ec);
        std::string portable = SceneSerializer::ToAssetPath(abs.string());
        std::replace(portable.begin(), portable.end(), '\\', '/');
        return portable;
    }

    void PrefabSerializer::ClearCache()
    {
        Templates().clear();
    }

    bool PrefabSerializer::Preload(const std::string& path)
    {
        return LoadTemplate(Resolve(path)) != nullptr;
    }

    namespace
    {
        struct OverrideCheck
        {
            uint64_t Entity = 0;
            bool Value = false;
            std::chrono::steady_clock::time_point Next{};
        } s_OverrideCheck;
    }

    namespace
    {
        // Replaces the subtree's IDs by the map (old -> new), and the references inside it too
        void ReassignIDs(Scene& scene, Entity root, const std::unordered_map<uint64_t, uint64_t>& map)
        {
            if (map.empty())
                return;
            std::vector<Entity> stack{ root };
            while (!stack.empty())
            {
                Entity e = stack.back();
                stack.pop_back();
                auto& id = e.GetComponent<IDComponent>();
                auto it = map.find((uint64_t)id.ID);
                if (it != map.end())
                    id.ID = it->second;
                for (Entity c : e.GetChildren())
                    stack.push_back(c);
            }
            scene.RemapEntityReferences(root, map);
        }
    }

    bool PrefabSerializer::Serialize(Entity root, const fs::path& filepath, bool keepIDs)
    {
        if (!root)
            return false;
        // Copy into a temporary scene: only the subtree, the root without a parent; the root's world transform
        // is stored as local
        auto temp = std::make_shared<Scene>();
        std::unordered_map<uint64_t, uint64_t> uuidMap;
        Entity copy = temp->DuplicateEntityTree(root, "", Entity{}, &uuidMap);
        temp->RemapEntityReferences(copy, uuidMap);
        // The IDs are kept (the temporary scene is empty, no clashes): when a canvas is turned into a UI Widget, the Director
        // tracks / script fields in the scene stay bound to the elements by their old IDs
        if (keepIDs)
        {
            std::unordered_map<uint64_t, uint64_t> back;
            for (const auto& [from, to] : uuidMap)
                back[to] = from;
            ReassignIDs(*temp, copy, back);
        }
        if (root.GetParent())
        {
            auto& tc = copy.GetComponent<TransformComponent>();
            Math::DecomposeTransform(root.GetComponent<TransformComponent>().WorldTransform, tc.Position, tc.Rotation, tc.Scale);
        }
        // The template root gives no reference to itself (nested prefabs stay marked in the
        // children)
        if (copy.HasComponent<PrefabInstanceComponent>())
            copy.RemoveComponent<PrefabInstanceComponent>();

        std::error_code ec;
        if (filepath.has_parent_path())
            fs::create_directories(filepath.parent_path(), ec);
        const std::string variantBase = GetVariantBase(filepath);
        std::ofstream out(filepath, std::ios::binary);
        if (!out.is_open())
        {
            CQ_CORE_ERROR("[Prefab] Cannot write {0}", filepath.string());
            return false;
        }
        SceneSerializer serializer(temp);
        // 394: the persistent IDs of the referenced assets (AssetIds) at the end of the file: an asset moved outside the editor is
        // found when opening
        std::stringstream full;
        serializer.SerializeToStream(full);
        if (!variantBase.empty())
            out << AssetGuid::WithTable(MakeVariantText(variantBase, full.str()));   // Variant: only the differences from the base are written
        else
            out << AssetGuid::WithTable(full.str());
        out.close();
        // The old template at the same path is invalid
        Templates().erase(fs::weakly_canonical(filepath, ec).string());
        CQ_CORE_INFO("[Prefab] Saved {0}", filepath.filename().string());
        return true;
    }

    Entity PrefabSerializer::Instantiate(Scene& scene, const std::string& path, Entity parent, std::unordered_map<uint64_t, uint64_t>* outUuidMap,
                                         bool keepFileIDs)
    {
        fs::path resolved = Resolve(path);
        PrefabTemplate* t = LoadTemplate(resolved);
        if (!t)
            return {};
        Entity source{ t->Root, t->TemplateScene.get() };
        std::unordered_set<uint64_t> usedBefore;
        if (keepFileIDs)
            for (auto e : scene.m_Registry.view<IDComponent>())
                usedBefore.insert((uint64_t)scene.m_Registry.get<IDComponent>(e).ID);
        std::unordered_map<uint64_t, uint64_t> uuidMap;
        Entity root = scene.DuplicateEntityTree(source, "", parent, &uuidMap);
        scene.RemapEntityReferences(root, uuidMap);
        // If the ID in the file is free in the scene the element takes it (if the same widget is built a second time,
        // its elements stay on new IDs)
        if (keepFileIDs)
        {
            std::unordered_map<uint64_t, uint64_t> newToFile;
            for (auto& [file, now] : uuidMap)
                if (!usedBefore.count(file))
                {
                    newToFile[now] = file;
                    now = file;
                }
            ReassignIDs(scene, root, newToFile);
        }
        if (outUuidMap)
            *outUuidMap = uuidMap;
        MarkInstance(root, ToProjectPath(resolved));
        scene.UpdateWorldTransforms();
        scene.OnEntityTreeSpawned(root);
        return root;
    }

    Entity PrefabSerializer::Deserialize(const std::shared_ptr<Scene>& scene, const fs::path& filepath, Entity parent)
    {
        return scene ? Instantiate(*scene, filepath.string(), parent) : Entity{};
    }

    Entity PrefabSerializer::FindInstanceRoot(Entity entity)
    {
        for (Entity e = entity; e; e = e.GetParent())
            if (e.HasComponent<PrefabInstanceComponent>())
                return e;
        return {};
    }

    std::string PrefabSerializer::GetPrefabPath(Entity entity)
    {
        Entity root = FindInstanceRoot(entity);
        return root ? root.GetComponent<PrefabInstanceComponent>().Prefab : std::string();
    }

    bool PrefabSerializer::HasOverrides(Entity instanceRoot)
    {
        Entity root = FindInstanceRoot(instanceRoot);
        if (!root)
            return false;
        // The Inspector asks every frame: the result is kept briefly (the wait proportional to the
        // cost of the measurement)
        const auto now = std::chrono::steady_clock::now();
        const uint64_t id = root.GetComponent<IDComponent>().ID;
        if (s_OverrideCheck.Entity == id && now < s_OverrideCheck.Next)
            return s_OverrideCheck.Value;

        const bool value = [&]() {
            const fs::path path = Resolve(root.GetComponent<PrefabInstanceComponent>().Prefab);
            std::error_code ec;
            if (!fs::exists(path, ec))
                return true;
            PrefabTemplate* t = LoadTemplate(path);
            if (!t)
                return false;
            // Both sides are written in the current format: so missing fields in an old file do not
            // count as changes
            std::stringstream baseText, fullText;
            SceneSerializer(t->TemplateScene).SerializeToStream(baseText);
            auto temp = std::make_shared<Scene>();
            std::unordered_map<uint64_t, uint64_t> uuidMap;
            Entity copy = temp->DuplicateEntityTree(root, "", Entity{}, &uuidMap);
            temp->RemapEntityReferences(copy, uuidMap);
            if (copy.HasComponent<PrefabInstanceComponent>())
                copy.RemoveComponent<PrefabInstanceComponent>();
            SceneSerializer(temp).SerializeToStream(fullText);
            YAML::Node base = YAML::Load(baseText.str()), full = YAML::Load(fullText.str());
            // The root's position, rotation and name belong to the instance (Unity does not count
            // them as overrides)
            auto normalizeRoot = [](YAML::Node doc) {
                std::set<uint64_t> children;
                if (doc["Hierarchy"])
                    for (const auto& r : doc["Hierarchy"])
                        children.insert(r["Child"].as<uint64_t>());
                for (YAML::Node e : doc["Entities"])
                    if (!children.count(e["Entity"].as<uint64_t>()))
                    {
                        if (e["TransformComponent"])
                        {
                            e["TransformComponent"].remove("Translation");
                            e["TransformComponent"].remove("Position");
                            e["TransformComponent"].remove("Rotation");
                        }
                        if (e["TagComponent"])
                            e["TagComponent"].remove("Tag");
                        break;
                    }
            };
            normalizeRoot(base);
            normalizeRoot(full);
            return !DiffDocuments(base, full).Empty();
        }();
        const auto cost = std::chrono::steady_clock::now() - now;
        s_OverrideCheck.Entity = id;
        s_OverrideCheck.Value = value;
        s_OverrideCheck.Next = std::chrono::steady_clock::now() + std::max<std::chrono::steady_clock::duration>(std::chrono::milliseconds(250), cost * 20);
        return value;
    }

    bool PrefabSerializer::ApplyInstance(Entity instanceRoot)
    {
        Entity root = FindInstanceRoot(instanceRoot);
        if (!root)
            return false;
        s_OverrideCheck.Entity = 0;
        const std::string path = root.GetComponent<PrefabInstanceComponent>().Prefab;
        return Serialize(root, Resolve(path));
    }

    Entity PrefabSerializer::RevertInstance(Entity instanceRoot)
    {
        Entity root = FindInstanceRoot(instanceRoot);
        if (!root)
            return {};
        s_OverrideCheck.Entity = 0;
        Scene* scene = root.GetScene();
        const std::string path = root.GetComponent<PrefabInstanceComponent>().Prefab;
        const TransformComponent transform = root.GetComponent<TransformComponent>();
        const std::string name = root.GetComponent<TagComponent>().Tag;
        Entity parent = root.GetParent();
        Entity fresh = Instantiate(*scene, path, parent);
        if (!fresh)
            return {};
        // The instance-level placement is kept: position, rotation, scale, name
        auto& tc = fresh.GetComponent<TransformComponent>();
        tc.Position = transform.Position;
        tc.Rotation = transform.Rotation;
        tc.Scale = transform.Scale;
        fresh.GetComponent<TagComponent>().Tag = name;
        scene->DestroyEntity(root);
        scene->UpdateWorldTransforms();
        return fresh;
    }
}
