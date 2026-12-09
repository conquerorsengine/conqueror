#include "GridSystem.h"
#include "Scene/Scene.h"
#include "Scene/Entity.h"
#include "Scene/Components.h"
#include "Renderer/Renderer2D.h"
#include "Renderer/RHI/Texture.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"
#include "Renderer/Utilities/Renderer3D/Mesh.h"
#include "Renderer/Utilities/Renderer3D/Material.h"
#include "Core/Debug/DebugDraw.h"
#include "Core/Serialization/SceneSerializer.h"
#include "Core/Serialization/PrefabSerializer.h"
#include "Core/Time/TimeManager.h"
#include "stb_image_write.h"
#include <stb_image.h>

#include <yaml-cpp/yaml.h>
#include <chrono>
#include <fstream>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <map>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include "Renderer/StbFlip.h"

namespace Conqueror::GridSystem
{
    namespace
    {
        constexpr float kSqrt3Half = 0.86602540378f;

        glm::vec2 Pitch(const GridComponent& g)
        {
            return glm::max(g.CellSize + g.CellGap, glm::vec2(1e-4f));
        }

        bool IsHex(const GridComponent& g) { return g.Layout == GridLayout::HexagonPointyTop || g.Layout == GridLayout::HexagonFlatTop; }

        // The scale that makes the hexagon lattice regular (neighbours at equal distances)
        glm::vec2 RegularScale(const GridComponent& g)
        {
            glm::vec2 p = Pitch(g);
            if (g.Layout == GridLayout::HexagonPointyTop) return { 1.0f / p.x, kSqrt3Half / (0.75f * p.y) };
            if (g.Layout == GridLayout::HexagonFlatTop) return { kSqrt3Half / (0.75f * p.x), 1.0f / p.y };
            return { 1.0f / p.x, 1.0f / p.y };
        }

        glm::ivec2 Axial(const GridComponent& g, const glm::ivec2& c)
        {
            if (g.Layout == GridLayout::HexagonPointyTop)
                return { c.x - (c.y - (c.y & 1)) / 2, c.y };
            return { c.x, c.y - (c.x - (c.x & 1)) / 2 };
        }

        glm::mat4 WorldMatrixOf(Entity e)
        {
            glm::mat4 m = e.GetComponent<TransformComponent>().GetTransform();
            for (Entity p = e.GetParent(); p; p = p.GetParent())
                m = p.GetComponent<TransformComponent>().GetTransform() * m;
            return m;
        }

        // GPU resource caches (emptied in Shutdown before the GL context closes)
        struct Caches
        {
            std::unordered_map<std::string, std::shared_ptr<Texture2D>> Textures;
            std::map<std::tuple<int, int, int, int>, std::shared_ptr<Mesh>> Prisms;
            std::unordered_map<std::string, std::shared_ptr<Material>> Materials;
        };
        Caches s_Caches;
        // 376: the tile edge frame textures (by the band width); released in Shutdown before the GL context
        // closes
        std::unordered_map<int, std::shared_ptr<Texture2D>> s_OutlineFrames;

        std::shared_ptr<Texture2D> TextureFor(const std::string& path)
        {
            if (path.empty())
                return nullptr;
            auto it = s_Caches.Textures.find(path);
            if (it != s_Caches.Textures.end())
                return it->second;
            // Project-relative paths ("Assets/...") are resolved relative to the project folder
            auto tex = Texture2D::Create(SceneSerializer::ResolveAssetPath(path));
            if (tex && !tex->GetRendererID())
                tex = nullptr;
            s_Caches.Textures[path] = tex;
            return tex;
        }
    }

    // ════════════════════════════════════════
    //  Matematik
    // ════════════════════════════════════════
    glm::vec2 CellToPlane(const GridComponent& g, const glm::ivec2& c)
    {
        glm::vec2 p = Pitch(g);
        switch (g.Layout)
        {
            case GridLayout::HexagonPointyTop: return { p.x * ((float)c.x + 0.5f * (float)(c.y & 1)), (float)c.y * 0.75f * p.y };
            case GridLayout::HexagonFlatTop: return { (float)c.x * 0.75f * p.x, p.y * ((float)c.y + 0.5f * (float)(c.x & 1)) };
            case GridLayout::Isometric: return { (float)(c.x - c.y) * p.x * 0.5f, (float)(c.x + c.y) * p.y * 0.5f };
            default: return { (float)c.x * p.x, (float)c.y * p.y };
        }
    }

    glm::ivec2 PlaneToCell(const GridComponent& g, const glm::vec2& pt)
    {
        glm::vec2 p = Pitch(g);
        switch (g.Layout)
        {
            case GridLayout::Isometric:
            {
                float a = pt.x / (p.x * 0.5f), b = pt.y / (p.y * 0.5f);
                return { (int)std::lround((a + b) * 0.5f), (int)std::lround((b - a) * 0.5f) };
            }
            case GridLayout::HexagonPointyTop:
            case GridLayout::HexagonFlatTop:
            {
                glm::ivec2 guess;
                if (g.Layout == GridLayout::HexagonPointyTop)
                {
                    guess.y = (int)std::lround(pt.y / (0.75f * p.y));
                    guess.x = (int)std::lround(pt.x / p.x - 0.5f * (float)(guess.y & 1));
                }
                else
                {
                    guess.x = (int)std::lround(pt.x / (0.75f * p.x));
                    guess.y = (int)std::lround(pt.y / p.y - 0.5f * (float)(guess.x & 1));
                }
                // The nearest centre (in the regular lattice measure) = the hexagon cell
                glm::vec2 s = RegularScale(g);
                glm::ivec2 best = guess;
                float bestDist = 1e30f;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        glm::ivec2 c = guess + glm::ivec2(dx, dy);
                        glm::vec2 d = (CellToPlane(g, c) - pt) * s;
                        float dist = glm::dot(d, d);
                        if (dist < bestDist) { bestDist = dist; best = c; }
                    }
                return best;
            }
            default:
                return { (int)std::lround(pt.x / p.x), (int)std::lround(pt.y / p.y) };
        }
    }

    glm::vec3 PlaneToLocal(const GridComponent& g, const glm::vec2& pt, float height)
    {
        return g.Plane == GridPlane::XZ ? glm::vec3(pt.x, height, -pt.y) : glm::vec3(pt.x, pt.y, height);
    }

    glm::vec2 LocalToPlane(const GridComponent& g, const glm::vec3& local)
    {
        return g.Plane == GridPlane::XZ ? glm::vec2(local.x, -local.z) : glm::vec2(local.x, local.y);
    }

    void CellCorners(const GridComponent& g, const glm::ivec2& cell, std::vector<glm::vec2>& out)
    {
        out.clear();
        glm::vec2 c = CellToPlane(g, cell);
        glm::vec2 s = glm::max(g.CellSize, glm::vec2(1e-4f));
        switch (g.Layout)
        {
            case GridLayout::HexagonPointyTop:
                out = { c + glm::vec2(0, s.y * 0.5f), c + glm::vec2(-s.x * 0.5f, s.y * 0.25f), c + glm::vec2(-s.x * 0.5f, -s.y * 0.25f),
                        c + glm::vec2(0, -s.y * 0.5f), c + glm::vec2(s.x * 0.5f, -s.y * 0.25f), c + glm::vec2(s.x * 0.5f, s.y * 0.25f) };
                break;
            case GridLayout::HexagonFlatTop:
                out = { c + glm::vec2(s.x * 0.5f, 0), c + glm::vec2(s.x * 0.25f, s.y * 0.5f), c + glm::vec2(-s.x * 0.25f, s.y * 0.5f),
                        c + glm::vec2(-s.x * 0.5f, 0), c + glm::vec2(-s.x * 0.25f, -s.y * 0.5f), c + glm::vec2(s.x * 0.25f, -s.y * 0.5f) };
                break;
            case GridLayout::Isometric:
                out = { c + glm::vec2(s.x * 0.5f, 0), c + glm::vec2(0, s.y * 0.5f), c + glm::vec2(-s.x * 0.5f, 0), c + glm::vec2(0, -s.y * 0.5f) };
                break;
            default:
                out = { c + glm::vec2(s.x * 0.5f, -s.y * 0.5f), c + glm::vec2(s.x * 0.5f, s.y * 0.5f), c + glm::vec2(-s.x * 0.5f, s.y * 0.5f),
                        c + glm::vec2(-s.x * 0.5f, -s.y * 0.5f) };
                break;
        }
    }

    std::vector<glm::ivec2> Neighbors(const GridComponent& g, const glm::ivec2& c, bool diagonals)
    {
        std::vector<glm::ivec2> out;
        if (g.Layout == GridLayout::HexagonPointyTop)
        {
            static const glm::ivec2 even[6] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { -1, 1 }, { 0, -1 }, { -1, -1 } };
            static const glm::ivec2 odd[6] = { { 1, 0 }, { -1, 0 }, { 1, 1 }, { 0, 1 }, { 1, -1 }, { 0, -1 } };
            const glm::ivec2* t = (c.y & 1) ? odd : even;
            for (int i = 0; i < 6; ++i) out.push_back(c + t[i]);
        }
        else if (g.Layout == GridLayout::HexagonFlatTop)
        {
            static const glm::ivec2 even[6] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { 1, -1 }, { -1, 0 }, { -1, -1 } };
            static const glm::ivec2 odd[6] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { 1, 1 }, { -1, 0 }, { -1, 1 } };
            const glm::ivec2* t = (c.x & 1) ? odd : even;
            for (int i = 0; i < 6; ++i) out.push_back(c + t[i]);
        }
        else
        {
            out = { c + glm::ivec2(1, 0), c + glm::ivec2(-1, 0), c + glm::ivec2(0, 1), c + glm::ivec2(0, -1) };
            if (diagonals)
            {
                out.push_back(c + glm::ivec2(1, 1));
                out.push_back(c + glm::ivec2(-1, 1));
                out.push_back(c + glm::ivec2(1, -1));
                out.push_back(c + glm::ivec2(-1, -1));
            }
        }
        return out;
    }

    int Distance(const GridComponent& g, const glm::ivec2& a, const glm::ivec2& b)
    {
        if (IsHex(g))
        {
            glm::ivec2 qa = Axial(g, a), qb = Axial(g, b);
            int dq = qa.x - qb.x, dr = qa.y - qb.y;
            return (std::abs(dq) + std::abs(dr) + std::abs(dq + dr)) / 2;
        }
        return std::abs(a.x - b.x) + std::abs(a.y - b.y);
    }

    std::vector<glm::ivec2> FindPath(const GridComponent& g, const TilemapComponent& map, const glm::ivec2& start, const glm::ivec2& goal, int maxIterations)
    {
        auto walkable = [&](const glm::ivec2& c, int& cost) {
            auto it = map.Cells.find(GridKey(c.x, c.y));
            if (it == map.Cells.end()) return false;
            int t = it->second.Tile;
            if (t < 0 || t >= (int)map.Palette.size() || !map.Palette[(size_t)t].Walkable) return false;
            cost = std::max(1, map.Palette[(size_t)t].Cost);
            return true;
        };
        int goalCost = 1;
        if (!walkable(goal, goalCost))
            return {};
        if (start == goal)
            return { start };
        struct Node { int F, G; uint64_t Key; };
        auto cmp = [](const Node& a, const Node& b) { return a.F > b.F || (a.F == b.F && a.G < b.G); };
        std::priority_queue<Node, std::vector<Node>, decltype(cmp)> open(cmp);
        std::unordered_map<uint64_t, int> gScore;
        std::unordered_map<uint64_t, uint64_t> cameFrom;
        uint64_t startKey = GridKey(start.x, start.y), goalKey = GridKey(goal.x, goal.y);
        gScore[startKey] = 0;
        open.push({ Distance(g, start, goal), 0, startKey });
        int iterations = 0;
        while (!open.empty() && iterations++ < maxIterations)
        {
            Node cur = open.top();
            open.pop();
            if (cur.Key == goalKey)
                break;
            auto gs = gScore.find(cur.Key);
            if (gs != gScore.end() && cur.G > gs->second)
                continue;
            glm::ivec2 c = GridKeyToCell(cur.Key);
            for (const glm::ivec2& n : Neighbors(g, c, false))
            {
                int cost = 1;
                if (!walkable(n, cost)) continue;
                uint64_t nk = GridKey(n.x, n.y);
                int ng = cur.G + cost;
                auto it = gScore.find(nk);
                if (it != gScore.end() && it->second <= ng) continue;
                gScore[nk] = ng;
                cameFrom[nk] = cur.Key;
                open.push({ ng + Distance(g, n, goal), ng, nk });
            }
        }
        if (!cameFrom.count(goalKey))
            return {};
        std::vector<glm::ivec2> path;
        for (uint64_t k = goalKey;; k = cameFrom[k])
        {
            path.push_back(GridKeyToCell(k));
            if (k == startKey || !cameFrom.count(k))
                break;
        }
        std::reverse(path.begin(), path.end());
        return path;
    }

    // ════════════════════════════════════════
    //  Asset helpers
    // ════════════════════════════════════════
    const GridComponent& GridOf(Entity e, Entity* gridEntity)
    {
        static const GridComponent s_Default;
        for (Entity p = e; p; p = p.GetParent())
            if (p.HasComponent<GridComponent>())
            {
                if (gridEntity) *gridEntity = p;
                return p.GetComponent<GridComponent>();
            }
        if (gridEntity) *gridEntity = Entity{};
        return s_Default;
    }

    glm::vec3 CellToWorld(Entity e, const glm::ivec2& cell, float height)
    {
        const GridComponent& g = GridOf(e);
        return glm::vec3(WorldMatrixOf(e) * glm::vec4(PlaneToLocal(g, CellToPlane(g, cell), height), 1.0f));
    }

    glm::ivec2 WorldToCell(Entity e, const glm::vec3& world)
    {
        const GridComponent& g = GridOf(e);
        glm::vec3 local = glm::vec3(glm::inverse(WorldMatrixOf(e)) * glm::vec4(world, 1.0f));
        return PlaneToCell(g, LocalToPlane(g, local));
    }

    bool RaycastPlane(Entity e, const glm::vec3& origin, const glm::vec3& direction, glm::vec3& hit)
    {
        const GridComponent& g = GridOf(e);
        glm::mat4 world = WorldMatrixOf(e);
        glm::mat4 inv = glm::inverse(world);
        glm::vec3 o = glm::vec3(inv * glm::vec4(origin, 1.0f));
        glm::vec3 d = glm::vec3(inv * glm::vec4(direction, 0.0f));
        int axis = g.Plane == GridPlane::XZ ? 1 : 2;
        if (std::fabs(d[axis]) < 1e-7f)
            return false;
        float t = -o[axis] / d[axis];
        if (t < 0.0f)
            return false;
        hit = glm::vec3(world * glm::vec4(o + d * t, 1.0f));
        return true;
    }

    void CellWorldCorners(Entity e, const glm::ivec2& cell, std::vector<glm::vec3>& out, float height)
    {
        const GridComponent& g = GridOf(e);
        glm::mat4 world = WorldMatrixOf(e);
        std::vector<glm::vec2> corners;
        CellCorners(g, cell, corners);
        out.clear();
        for (auto& p : corners)
            out.push_back(glm::vec3(world * glm::vec4(PlaneToLocal(g, p, height), 1.0f)));
    }

    std::shared_ptr<Texture2D> TileTexture(const std::string& path)
    {
        return TextureFor(path);
    }

    void SetTile(TilemapComponent& map, const glm::ivec2& cell, int tile, const glm::vec4& color)
    {
        if (tile < 0)
        {
            ClearTile(map, cell);
            return;
        }
        TileCell& c = map.Cells[GridKey(cell.x, cell.y)];
        c.Tile = tile;
        c.Color = color;
        map.Version++;
    }

    void ClearTile(TilemapComponent& map, const glm::ivec2& cell)
    {
        if (map.Cells.erase(GridKey(cell.x, cell.y)))
            map.Version++;
    }

    int GetTile(const TilemapComponent& map, const glm::ivec2& cell)
    {
        auto it = map.Cells.find(GridKey(cell.x, cell.y));
        return it == map.Cells.end() ? -1 : it->second.Tile;
    }

    void BoxFill(TilemapComponent& map, glm::ivec2 a, glm::ivec2 b, int tile)
    {
        glm::ivec2 mn = glm::min(a, b), mx = glm::max(a, b);
        for (int y = mn.y; y <= mx.y; ++y)
            for (int x = mn.x; x <= mx.x; ++x)
            {
                if (tile < 0) map.Cells.erase(GridKey(x, y));
                else map.Cells[GridKey(x, y)] = TileCell{ tile, glm::vec4(1.0f), 0.0f };
            }
        map.Version++;
    }

    void FloodFill(const GridComponent& g, TilemapComponent& map, const glm::ivec2& start, int tile, int limit)
    {
        int target = GetTile(map, start);
        if (target == tile)
            return;
        std::vector<glm::ivec2> stack{ start };
        std::unordered_set<uint64_t> seen;
        int count = 0;
        while (!stack.empty() && count < limit)
        {
            glm::ivec2 c = stack.back();
            stack.pop_back();
            uint64_t k = GridKey(c.x, c.y);
            if (!seen.insert(k).second || GetTile(map, c) != target)
                continue;
            if (tile < 0) map.Cells.erase(k);
            else map.Cells[k] = TileCell{ tile, glm::vec4(1.0f), 0.0f };
            ++count;
            // Prevent unbounded spreading while filling an empty area: a distance limit to the
            // start
            for (auto& n : Neighbors(g, c, false))
                if (target >= 0 || Distance(g, n, start) <= 24)
                    stack.push_back(n);
        }
        map.Version++;
    }

    // ════════════════════════════════════════
    //  Auto-tiling (autotile / terrain)
    // ════════════════════════════════════════
    namespace
    {
        // 8 neighbour bits: N=1 NE=2 E=4 SE=8 S=16 SW=32 W=64 NW=128 (N = +y)
        constexpr int kN = 1, kNE = 2, kE = 4, kSE = 8, kS = 16, kSW = 32, kW = 64, kNW = 128;

        // A corner counts only if both neighbouring edges are connected too (47 unique patterns)
        int ReduceBlob(int m)
        {
            int r = m & (kN | kE | kS | kW);
            if ((m & kNE) && (m & kN) && (m & kE)) r |= kNE;
            if ((m & kSE) && (m & kS) && (m & kE)) r |= kSE;
            if ((m & kSW) && (m & kS) && (m & kW)) r |= kSW;
            if ((m & kNW) && (m & kN) && (m & kW)) r |= kNW;
            return r;
        }

        // 256 patterns -> a 0..46 atlas index (the unique reduced patterns in increasing order); the inverse
        // table for the template
        const std::array<int, 256>& BlobTable(std::vector<int>* canonicalOut = nullptr)
        {
            static std::array<int, 256> s_Table{};
            static std::vector<int> s_Canonical;
            if (s_Canonical.empty())
            {
                for (int m = 0; m < 256; ++m)
                {
                    const int r = ReduceBlob(m);
                    if (std::find(s_Canonical.begin(), s_Canonical.end(), r) == s_Canonical.end())
                        s_Canonical.push_back(r);
                }
                std::sort(s_Canonical.begin(), s_Canonical.end());
                for (int m = 0; m < 256; ++m)
                    s_Table[(size_t)m] = (int)(std::find(s_Canonical.begin(), s_Canonical.end(), ReduceBlob(m)) - s_Canonical.begin());
            }
            if (canonicalOut)
                *canonicalOut = s_Canonical;
            return s_Table;
        }

        bool Connects(const TilemapComponent& map, const TileDefinition& def, int tile, const glm::ivec2& cell)
        {
            auto it = map.Cells.find(GridKey(cell.x, cell.y));
            if (it == map.Cells.end() || it->second.Tile < 0 || it->second.Tile >= (int)map.Palette.size())
                return false;
            if (it->second.Tile == tile)
                return true;
            return def.Terrain >= 0 && map.Palette[(size_t)it->second.Tile].Terrain == def.Terrain;
        }
    }

    glm::ivec2 AutotileAtlasSize(int mode)
    {
        return mode == 2 ? glm::ivec2(8, 6) : glm::ivec2(4, 4);
    }

    int AutotileIndex(const TilemapComponent& map, const glm::ivec2& cell)
    {
        auto it = map.Cells.find(GridKey(cell.x, cell.y));
        if (it == map.Cells.end() || it->second.Tile < 0 || it->second.Tile >= (int)map.Palette.size())
            return -1;
        const int tile = it->second.Tile;
        const TileDefinition& def = map.Palette[(size_t)tile];
        if (def.Autotile == 0)
            return -1;
        auto at = [&](int dx, int dy) { return Connects(map, def, tile, cell + glm::ivec2(dx, dy)); };
        if (def.Autotile == 1)
            return (at(0, 1) ? 1 : 0) | (at(1, 0) ? 2 : 0) | (at(0, -1) ? 4 : 0) | (at(-1, 0) ? 8 : 0);
        int m = 0;
        if (at(0, 1)) m |= kN;
        if (at(1, 1)) m |= kNE;
        if (at(1, 0)) m |= kE;
        if (at(1, -1)) m |= kSE;
        if (at(0, -1)) m |= kS;
        if (at(-1, -1)) m |= kSW;
        if (at(-1, 0)) m |= kW;
        if (at(-1, 1)) m |= kNW;
        return BlobTable()[(size_t)m];
    }

    bool WriteAutotileTemplate(int mode, int tilePixels, const std::string& path)
    {
        mode = mode == 2 ? 2 : 1;
        const int t = std::clamp(tilePixels, 8, 256);
        const glm::ivec2 atlas = AutotileAtlasSize(mode);
        const int w = atlas.x * t, h = atlas.y * t;
        std::vector<uint8_t> px((size_t)w * h * 4, 0);
        std::vector<int> canonical;
        BlobTable(&canonical);
        const int slots = mode == 2 ? (int)canonical.size() : 16;
        const int border = std::max(2, t / 6);
        const uint8_t fill[4] = { 112, 184, 92, 255 }, edge[4] = { 58, 104, 46, 255 };
        for (int slot = 0; slot < slots; ++slot)
        {
            int m;
            if (mode == 2)
                m = canonical[(size_t)slot];
            else
                m = ((slot & 1) ? kN : 0) | ((slot & 2) ? kE : 0) | ((slot & 4) ? kS : 0) | ((slot & 8) ? kW : 0);
            const int ox = (slot % atlas.x) * t, oy = (slot / atlas.x) * t;   // the row from the top in the image
            for (int y = 0; y < t; ++y)
                for (int x = 0; x < t; ++x)
                {
                    // The image rows go top to bottom; the local "north" = the top edge
                    const bool north = y < border, south = y >= t - border, west = x < border, east = x >= t - border;
                    bool dark = (north && !(m & kN)) || (south && !(m & kS)) || (west && !(m & kW)) || (east && !(m & kE));
                    // An inner corner: two edges connected but the diagonal not connected
                    if (mode == 2)
                        dark = dark || (north && east && (m & kN) && (m & kE) && !(m & kNE)) || (south && east && (m & kS) && (m & kE) && !(m & kSE))
                                    || (south && west && (m & kS) && (m & kW) && !(m & kSW)) || (north && west && (m & kN) && (m & kW) && !(m & kNW));
                    uint8_t* p = &px[((size_t)(oy + y) * w + (size_t)(ox + x)) * 4];
                    const uint8_t* c = dark ? edge : fill;
                    p[0] = c[0]; p[1] = c[1]; p[2] = c[2]; p[3] = c[3];
                }
        }
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
        return stbi_write_png(path.c_str(), w, h, 4, px.data(), w * 4) != 0;
    }

    // ════════════════════════════════════════
    //  Tile assets
    // ════════════════════════════════════════
    void EmitTileDefinition(YAML::Emitter& out, const TileDefinition& t)
    {
        out << YAML::BeginMap;
        out << YAML::Key << "Name" << YAML::Value << t.Name;
        out << YAML::Key << "Color" << YAML::Value << YAML::Flow << YAML::BeginSeq << t.Color.r << t.Color.g << t.Color.b << t.Color.a << YAML::EndSeq;
        out << YAML::Key << "Texture" << YAML::Value << t.Texture;
        out << YAML::Key << "Solid" << YAML::Value << t.Solid;
        if (t.SpriteCollider)
            out << YAML::Key << "ColliderType" << YAML::Value << "Sprite";
        if (t.LockColor)
            out << YAML::Key << "LockColor" << YAML::Value << true;
        if (t.LockTransform)
            out << YAML::Key << "LockTransform" << YAML::Value << true;
        if (!t.GameObject.empty())
        {
            out << YAML::Key << "GameObject" << YAML::Value << t.GameObject;
            out << YAML::Key << "InstantiateRuntimeOnly" << YAML::Value << t.GameObjectRuntimeOnly;
        }
        out << YAML::Key << "Walkable" << YAML::Value << t.Walkable;
        out << YAML::Key << "Cost" << YAML::Value << t.Cost;
        out << YAML::Key << "Height" << YAML::Value << t.Height;
        if (t.Autotile)
            out << YAML::Key << "Autotile" << YAML::Value << t.Autotile;
        if (t.Terrain >= 0)
            out << YAML::Key << "Terrain" << YAML::Value << t.Terrain;
        if (!t.Asset.empty())
            out << YAML::Key << "Asset" << YAML::Value << t.Asset;
        if (!t.Rules.empty())
        {
            out << YAML::Key << "Rules" << YAML::Value << YAML::BeginSeq;
            for (const auto& r : t.Rules)
            {
                out << YAML::BeginMap;
                out << YAML::Key << "Neighbors" << YAML::Value << YAML::Flow << YAML::BeginSeq;
                for (int n : r.Neighbors) out << n;
                out << YAML::EndSeq;
                out << YAML::Key << "Texture" << YAML::Value << r.Texture;
                out << YAML::Key << "Rotation" << YAML::Value << r.Rotation;
                out << YAML::EndMap;
            }
            out << YAML::EndSeq;
        }
        if (!t.Frames.empty())
        {
            out << YAML::Key << "Frames" << YAML::Value << YAML::BeginSeq;
            for (const auto& f : t.Frames) out << f;
            out << YAML::EndSeq;
            out << YAML::Key << "FrameRate" << YAML::Value << t.FrameRate;
        }
        out << YAML::EndMap;
    }

    void ReadTileDefinition(const YAML::Node& t, TileDefinition& def)
    {
        if (t["Name"]) def.Name = t["Name"].as<std::string>();
        if (auto c = t["Color"]; c && c.IsSequence() && c.size() == 4)
            def.Color = { c[0].as<float>(), c[1].as<float>(), c[2].as<float>(), c[3].as<float>() };
        if (t["Texture"]) def.Texture = t["Texture"].as<std::string>();
        if (t["Solid"]) def.Solid = t["Solid"].as<bool>();
        def.SpriteCollider = t["ColliderType"] && t["ColliderType"].as<std::string>() == "Sprite";
        def.LockColor = t["LockColor"] && t["LockColor"].as<bool>();
        def.LockTransform = t["LockTransform"] && t["LockTransform"].as<bool>();
        def.GameObject = t["GameObject"] ? t["GameObject"].as<std::string>() : std::string();
        def.GameObjectRuntimeOnly = !t["InstantiateRuntimeOnly"] || t["InstantiateRuntimeOnly"].as<bool>();
        if (t["Walkable"]) def.Walkable = t["Walkable"].as<bool>();
        if (t["Cost"]) def.Cost = t["Cost"].as<int>();
        if (t["Height"]) def.Height = t["Height"].as<float>();
        if (t["Autotile"]) def.Autotile = t["Autotile"].as<int>();
        if (t["Terrain"]) def.Terrain = t["Terrain"].as<int>();
        if (t["Asset"]) def.Asset = t["Asset"].as<std::string>();
        def.Rules.clear();
        if (auto rules = t["Rules"]; rules && rules.IsSequence())
            for (const auto& r : rules)
            {
                TileRule rule;
                if (auto n = r["Neighbors"]; n && n.IsSequence())
                    for (size_t i = 0; i < 8 && i < n.size(); ++i)
                        rule.Neighbors[i] = std::clamp(n[i].as<int>(), 0, 2);
                if (r["Texture"]) rule.Texture = r["Texture"].as<std::string>();
                if (r["Rotation"]) rule.Rotation = r["Rotation"].as<int>();
                def.Rules.push_back(rule);
            }
        def.Frames.clear();
        if (auto frames = t["Frames"]; frames && frames.IsSequence())
            for (const auto& f : frames)
                def.Frames.push_back(f.as<std::string>());
        if (t["FrameRate"]) def.FrameRate = t["FrameRate"].as<float>();
    }

    bool SaveTileAsset(const std::string& path, const TileDefinition& def)
    {
        TileDefinition copy = def;
        copy.Asset.clear();
        YAML::Emitter out;
        out << YAML::BeginMap << YAML::Key << "Tile" << YAML::Value;
        EmitTileDefinition(out, copy);
        out << YAML::EndMap;
        std::ofstream f(SceneSerializer::ResolveAssetPath(path), std::ios::trunc);
        if (!f)
            return false;
        f << out.c_str() << "\n";
        return true;
    }

    bool LoadTileAsset(const std::string& path, TileDefinition& def)
    {
        struct Cached { TileDefinition Def; std::filesystem::file_time_type Time; };
        static std::unordered_map<std::string, Cached> cache;
        const std::string file = SceneSerializer::ResolveAssetPath(path);
        std::error_code ec;
        const auto t = std::filesystem::last_write_time(file, ec);
        if (ec)
            return false;
        auto it = cache.find(file);
        if (it == cache.end() || it->second.Time != t)
        {
            try
            {
                YAML::Node root = YAML::LoadFile(file);
                if (!root["Tile"])
                    return false;
                TileDefinition loaded;
                ReadTileDefinition(root["Tile"], loaded);
                it = cache.insert_or_assign(file, Cached{ loaded, t }).first;
            }
            catch (...) { return false; }
        }
        def = it->second.Def;
        return true;
    }

    void SyncTileAssets(TilemapComponent& map)
    {
        for (auto& def : map.Palette)
        {
            if (def.Asset.empty())
                continue;
            TileDefinition fresh;
            if (!LoadTileAsset(def.Asset, fresh))
                continue;
            fresh.Asset = def.Asset;
            YAML::Emitter a, b;
            EmitTileDefinition(a, def);
            EmitTileDefinition(b, fresh);
            if (std::string(a.c_str()) != b.c_str())
            {
                def = fresh;
                map.Version++;
            }
        }
    }

    namespace
    {
        // Neighbour order: N, NE, E, SE, S, SW, W, NW
        const glm::ivec2 kRuleOffsets[8] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 } };

        bool SameTile(const TilemapComponent& map, int tile, const glm::ivec2& cell)
        {
            auto it = map.Cells.find(GridKey(cell.x, cell.y));
            if (it == map.Cells.end() || it->second.Tile < 0 || it->second.Tile >= (int)map.Palette.size())
                return false;
            if (it->second.Tile == tile)
                return true;
            const auto& a = map.Palette[(size_t)tile];
            return !a.Asset.empty() && a.Asset == map.Palette[(size_t)it->second.Tile].Asset;
        }
    }

    const std::string& ResolveTileTexture(const TilemapComponent& map, const glm::ivec2& cell, int& rotation, double time)
    {
        static const std::string empty;
        rotation = 0;
        auto it = map.Cells.find(GridKey(cell.x, cell.y));
        if (it == map.Cells.end() || it->second.Tile < 0 || it->second.Tile >= (int)map.Palette.size())
            return empty;
        const int tile = it->second.Tile;
        const TileDefinition& def = map.Palette[(size_t)tile];
        if (!def.Frames.empty() && def.FrameRate > 0.0f)
        {
            const size_t frame = (size_t)(time * def.FrameRate) % def.Frames.size();
            return def.Frames[frame];
        }
        if (!def.Rules.empty())
        {
            bool here[8];
            for (int i = 0; i < 8; ++i)
                here[i] = SameTile(map, tile, cell + kRuleOffsets[i]);
            for (const auto& rule : def.Rules)
            {
                const int turns = rule.Rotation == 1 ? 4 : 1;
                for (int k = 0; k < turns; ++k)
                {
                    bool ok = true;
                    for (int i = 0; i < 8 && ok; ++i)
                    {
                        // The pattern is rotated by k*90°: rule neighbour i falls in direction (i +
                        // 2k) in the world
                        const int want = rule.Neighbors[i];
                        const bool has = here[(i + 2 * k) % 8];
                        ok = want == 0 || (want == 1 && has) || (want == 2 && !has);
                    }
                    if (ok)
                    {
                        rotation = k;
                        return rule.Texture.empty() ? def.Texture : rule.Texture;
                    }
                }
            }
        }
        return def.Texture;
    }

    bool SavePalette(const std::string& path, const TilePaletteAsset& palette)
    {
        YAML::Emitter out;
        out << YAML::BeginMap << YAML::Key << "TilePalette" << YAML::Value << YAML::BeginMap;
        out << YAML::Key << "Layout" << YAML::Value << (int)palette.Layout;
        out << YAML::Key << "CellSize" << YAML::Value << YAML::Flow << YAML::BeginSeq << palette.CellSize.x << palette.CellSize.y << YAML::EndSeq;
        out << YAML::Key << "Tiles" << YAML::Value << YAML::BeginSeq;
        for (const auto& t : palette.Tiles) out << t;
        out << YAML::EndSeq;
        if (palette.Positions.size() == palette.Tiles.size() && !palette.Positions.empty())
        {
            out << YAML::Key << "Positions" << YAML::Value << YAML::BeginSeq;
            for (const auto& p : palette.Positions) out << YAML::Flow << YAML::BeginSeq << p.x << p.y << YAML::EndSeq;
            out << YAML::EndSeq;
        }
        out << YAML::EndMap << YAML::EndMap;
        std::ofstream f(SceneSerializer::ResolveAssetPath(path), std::ios::trunc);
        if (!f)
            return false;
        f << out.c_str() << "\n";
        return true;
    }

    bool LoadPalette(const std::string& path, TilePaletteAsset& palette)
    {
        try
        {
            YAML::Node root = YAML::LoadFile(SceneSerializer::ResolveAssetPath(path));
            YAML::Node n = root["TilePalette"];
            if (!n)
                return false;
            palette = {};
            if (n["Layout"]) palette.Layout = (GridLayout)std::clamp(n["Layout"].as<int>(), 0, 3);
            if (auto c = n["CellSize"]; c && c.IsSequence() && c.size() == 2) palette.CellSize = { c[0].as<float>(), c[1].as<float>() };
            if (auto t = n["Tiles"]; t && t.IsSequence())
                for (const auto& p : t) palette.Tiles.push_back(p.as<std::string>());
            if (auto ps = n["Positions"]; ps && ps.IsSequence() && ps.size() == palette.Tiles.size())
                for (const auto& p : ps)
                    palette.Positions.push_back({ p[0].as<int>(), p[1].as<int>() });
            if (palette.Positions.size() != palette.Tiles.size())
            {
                // The old (position-less) palette: laid out in rows in order
                palette.Positions.clear();
                for (size_t i = 0; i < palette.Tiles.size(); ++i)
                    palette.Positions.push_back(palette.FreePosition());
            }
            return true;
        }
        catch (...) { return false; }
    }

    // ════════════════════════════════════════
    //  Drawing
    // ════════════════════════════════════════
    bool TileOpaqueBounds(const std::string& texture, glm::vec4& uvMinMax)
    {
        static std::unordered_map<std::string, std::pair<bool, glm::vec4>> cache;
        if (texture.empty())
            return false;
        auto it = cache.find(texture);
        if (it == cache.end())
        {
            std::pair<bool, glm::vec4> entry{ false, glm::vec4(0.0f, 0.0f, 1.0f, 1.0f) };
            int w = 0, h = 0, n = 0;
            const StbFlipScope stbFlip(false);
            if (unsigned char* px = stbi_load(SceneSerializer::ResolveAssetPath(texture).c_str(), &w, &h, &n, 4))
            {
                int x0 = w, y0 = h, x1 = -1, y1 = -1;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                        if (px[((size_t)y * (size_t)w + (size_t)x) * 4 + 3] > 64)
                        {
                            x0 = std::min(x0, x); x1 = std::max(x1, x);
                            y0 = std::min(y0, y); y1 = std::max(y1, y);
                        }
                stbi_image_free(px);
                if (x1 >= x0 && y1 >= y0)
                    // Row 0 is the top of the image; in the texture coordinates v goes bottom to
                    // top
                    entry = { true, glm::vec4((float)x0 / (float)w, 1.0f - (float)(y1 + 1) / (float)h, (float)(x1 + 1) / (float)w, 1.0f - (float)y0 / (float)h) };
            }
            it = cache.emplace(texture, entry).first;
        }
        uvMinMax = it->second.second;
        return it->second.first;
    }

    void SyncTileObjects(Scene& scene, bool runtime)
    {
        auto& reg = scene.m_Registry;
        // The last synced version per tilemap (editor: only when it changes)
        static std::unordered_map<uint64_t, uint32_t> s_Synced;
        static const Scene* s_SyncedScene = nullptr;
        if (s_SyncedScene != &scene)
        {
            s_Synced.clear();
            s_SyncedScene = &scene;
        }
        std::vector<entt::entity> remove;
        if (runtime)
        {
            reg.view<TileObjectComponent>().each([&](auto h, auto& t) { if (t.EditorPreview) remove.push_back(h); });
            for (auto h : remove)
                if (reg.valid(h))
                    scene.DestroyEntity(Entity{ h, &scene });
            remove.clear();
        }
        std::vector<entt::entity> maps;
        reg.view<TilemapComponent>().each([&](auto h, auto&) { maps.push_back(h); });
        for (auto h : maps)
        {
            Entity e{ h, &scene };
            auto& map = e.GetComponent<TilemapComponent>();
            const uint64_t id = (uint64_t)e.GetComponent<IDComponent>().ID;
            if (!runtime)
            {
                auto sv = s_Synced.find(id);
                if (sv != s_Synced.end() && sv->second == map.Version)
                    continue;
                s_Synced[id] = map.Version;
                // This map's previews are rebuilt from scratch
                reg.view<TileObjectComponent>().each([&](auto oh, auto& t) { if (t.EditorPreview && t.Tilemap == id) remove.push_back(oh); });
                for (auto oh : remove)
                    if (reg.valid(oh))
                        scene.DestroyEntity(Entity{ oh, &scene });
                remove.clear();
            }
            bool any = false;
            for (const auto& def : map.Palette)
                any |= !def.GameObject.empty() && (runtime || !def.GameObjectRuntimeOnly);
            if (!any)
                continue;
            const GridComponent& g = GridOf(e);
            for (const auto& [key, cell] : map.Cells)
            {
                if (cell.Tile < 0 || cell.Tile >= (int)map.Palette.size())
                    continue;
                const TileDefinition& def = map.Palette[(size_t)cell.Tile];
                if (def.GameObject.empty() || (!runtime && def.GameObjectRuntimeOnly))
                    continue;
                Entity inst = PrefabSerializer::Instantiate(scene, def.GameObject, e);
                if (!inst)
                    continue;
                const glm::ivec2 c = GridKeyToCell(key);
                auto& tc = inst.GetComponent<TransformComponent>();
                tc.Position = PlaneToLocal(g, CellToPlane(g, c), cell.Elevation);
                // The cell transform's quarter turn around the grid plane's normal (Unity: the cell matrix is applied to the
                // instance)
                const float turn = glm::radians(90.0f * (float)TileTurns(cell.Transform));
                if (g.Plane == GridPlane::XZ) tc.Rotation.y += turn; else tc.Rotation.z += turn;
                auto& to = inst.AddOrReplaceComponent<TileObjectComponent>();
                to.Tilemap = id;
                to.CellX = c.x;
                to.CellY = c.y;
                to.EditorPreview = !runtime;
            }
        }
    }

    namespace
    {
        struct EditorFocus { uint32_t Tilemap = 0, Grid = 0; int Mode = 0; uint64_t Frame = 0; } s_Focus;

        // In Focus Mode the tilemaps out of focus are faded (Unity: Focus On Tilemap / Grid)
        float FocusAlpha(Scene& scene, Entity e)
        {
            if (s_Focus.Mode == 0 || scene.IsRuntimeScene() || TimeManager::GetFrameCount() > s_Focus.Frame + 1)
                return 1.0f;
            if ((uint32_t)e == s_Focus.Tilemap)
                return 1.0f;
            if (s_Focus.Mode == 2 && s_Focus.Grid != 0 && e.GetParent() && (uint32_t)e.GetParent() == s_Focus.Grid)
                return 1.0f;
            return 0.25f;
        }
    }

    void SetEditorFocus(uint32_t tilemapEntity, uint32_t gridEntity, int mode)
    {
        s_Focus = { tilemapEntity, gridEntity, mode, TimeManager::GetFrameCount() };
    }

    namespace
    {
        // 376: the tile edge frame texture. The edges used to be drawn as four thin quads per cell (4 % of the cell): far away, quads
        // thinner than a pixel hit the pixel centre in some places and missed in others, and irregular dark vertical lines and
        // broken-looking columns came up on the tiles. The frame is now a single quad covering the cell: the edge band's share falling on
        // every texel is written in the alpha, and the mip chain and trilinear filtering thin the band by its area as it gets farther
        // (uniform like SSAA), sharp up close
        std::shared_ptr<Texture2D> OutlineFrameTexture(float band)
        {
            auto& s_Frames = s_OutlineFrames;
            const int key = (int)std::lround(std::clamp(band, 0.001f, 0.25f) * 10000.0f);
            if (auto it = s_Frames.find(key); it != s_Frames.end())
                return it->second;
            constexpr uint32_t N = 1024;
            const float b = (float)key / 10000.0f;
            auto bandCoverage = [&](uint32_t i) {
                const float t0 = (float)i / (float)N, t1 = (float)(i + 1) / (float)N;
                const float lo = std::max(0.0f, std::min(t1, b) - t0);            // the [0, b] band
                const float hi = std::max(0.0f, t1 - std::max(t0, 1.0f - b));     // the [1 - b, 1] band
                return std::clamp((lo + hi) * (float)N, 0.0f, 1.0f);
            };
            std::vector<float> cov(N);
            for (uint32_t i = 0; i < N; ++i)
                cov[i] = bandCoverage(i);
            std::vector<unsigned char> px((size_t)N * N * 4);
            for (uint32_t y = 0; y < N; ++y)
                for (uint32_t x = 0; x < N; ++x)
                {
                    const float a = 1.0f - (1.0f - cov[x]) * (1.0f - cov[y]);   // the union of the vertical and horizontal bands
                    unsigned char* q = &px[((size_t)y * N + x) * 4];
                    q[0] = q[1] = q[2] = 255;
                    q[3] = (unsigned char)std::lround(a * 255.0f);
                }
            auto tex = Texture2D::CreateFromRawBGRA(N, N, px.data());
            s_Frames[key] = tex;
            return tex;
        }
    }

    void DrawTilemap2D(Scene& scene, Entity e)
    {
        auto& map = e.GetComponent<TilemapComponent>();
        SyncTileAssets(map);
        if (map.Cells.empty())
            return;
        static const auto s_Start = std::chrono::steady_clock::now();
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - s_Start).count();
        const GridComponent& g = GridOf(e);
        glm::mat4 world = WorldMatrixOf(e);
        auto toWorld = [&](const glm::vec2& p) { return glm::vec3(world * glm::vec4(PlaneToLocal(g, p, 0.0f), 1.0f)); };
        std::vector<glm::vec2> corners;
        auto white = Renderer2D::GetWhiteTexture();
        const float outline = std::min(g.CellSize.x, g.CellSize.y) * 0.04f;
        const float focusAlpha = FocusAlpha(scene, e);
        for (const auto& [key, cell] : map.Cells)
        {
            if (cell.Tile < 0 || cell.Tile >= (int)map.Palette.size())
                continue;
            const TileDefinition& def = map.Palette[(size_t)cell.Tile];
            glm::vec4 color = def.Color * cell.Color * map.Tint;
            color.a *= focusAlpha;
            glm::ivec2 c = GridKeyToCell(key);
            int turns = 0;
            const std::string& texPath = ResolveTileTexture(map, c, turns, now);
            auto tex = texPath.empty() ? white : TextureFor(texPath);
            if (!tex) tex = white;
            CellCorners(g, c, corners);
            // Texture coordinates: relative to the cell's bounding box
            glm::vec2 mn(1e30f), mx(-1e30f);
            for (auto& p : corners) { mn = glm::min(mn, p); mx = glm::max(mx, p); }
            glm::vec2 uvMin(0.0f), uvSize(1.0f);
            // Auto-tiling: the atlas cell (row 0 is the top of the image; the texture is loaded
            // flipped vertically)
            if (def.Autotile != 0 && corners.size() == 4)
            {
                const int index = AutotileIndex(map, c);
                const glm::ivec2 atlas = AutotileAtlasSize(def.Autotile);
                if (index >= 0)
                {
                    uvSize = glm::vec2(1.0f / (float)atlas.x, 1.0f / (float)atlas.y);
                    uvMin = glm::vec2((float)(index % atlas.x) * uvSize.x, 1.0f - (float)(index / atlas.x + 1) * uvSize.y);
                }
            }
            auto uvOf = [&, &cell = cell](const glm::vec2& p) {   // the binding through an init-capture (clang 15)
                glm::vec2 t = (p - mn) / glm::max(mx - mn, glm::vec2(1e-5f));
                // The cell transform (the rotation / flip the brush gives with [ ] / Shift+[ ])
                t = ApplyTileTransform(cell.Transform, t);
                // Rule Tile rotation: the texture rotates in 90° steps around the cell centre
                for (int k = 0; k < turns; ++k)
                    t = glm::vec2(t.y, 1.0f - t.x);
                return uvMin + t * uvSize;
            };
            if (corners.size() == 4)
            {
                glm::vec3 pos[4] = { toWorld(corners[3]), toWorld(corners[0]), toWorld(corners[1]), toWorld(corners[2]) };
                glm::vec2 uv[4] = { uvOf(corners[3]), uvOf(corners[0]), uvOf(corners[1]), uvOf(corners[2]) };
                Renderer2D::DrawQuadCorners(pos, uv, tex, color);
            }
            else if (corners.size() == 6)
            {
                // Hexagon = two quads (0-1-2-3 and 3-4-5-0)
                glm::vec3 a[4] = { toWorld(corners[0]), toWorld(corners[1]), toWorld(corners[2]), toWorld(corners[3]) };
                glm::vec2 au[4] = { uvOf(corners[0]), uvOf(corners[1]), uvOf(corners[2]), uvOf(corners[3]) };
                glm::vec3 b[4] = { toWorld(corners[3]), toWorld(corners[4]), toWorld(corners[5]), toWorld(corners[0]) };
                glm::vec2 bu[4] = { uvOf(corners[3]), uvOf(corners[4]), uvOf(corners[5]), uvOf(corners[0]) };
                Renderer2D::DrawQuadCorners(a, au, tex, color);
                Renderer2D::DrawQuadCorners(b, bu, tex, color);
            }
            // On auto-tiled tiles the atlas draws the edges
            if (map.Outline && outline > 0.0f && def.Autotile == 0)
            {
                glm::vec2 center = CellToPlane(g, c);
                glm::vec4 edge(color.r * 0.55f, color.g * 0.55f, color.b * 0.55f, color.a);
                // A quad cell (square, rectangle, isometric rhombus): the share of the old inset ('outline' from the corner toward
                // the centre) on each axis is outline / (2 * the corner-centre distance); a single frame quad
                std::shared_ptr<Texture2D> frame;
                if (corners.size() == 4)
                    if (const float half = glm::length(center - corners[0]); half > 1e-5f)
                        frame = OutlineFrameTexture(outline / (2.0f * half));
                if (frame)
                {
                    glm::vec3 q[4] = { toWorld(corners[3]), toWorld(corners[0]), toWorld(corners[1]), toWorld(corners[2]) };
                    glm::vec2 uv[4] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
                    Renderer2D::DrawQuadCorners(q, uv, frame, edge);
                }
                else
                for (size_t i = 0; i < corners.size(); ++i)
                {
                    glm::vec2 p0 = corners[i], p1 = corners[(i + 1) % corners.size()];
                    glm::vec2 in0 = p0 + glm::normalize(center - p0) * outline, in1 = p1 + glm::normalize(center - p1) * outline;
                    glm::vec3 q[4] = { toWorld(p0), toWorld(p1), toWorld(in1), toWorld(in0) };
                    glm::vec2 uv[4] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
                    Renderer2D::DrawQuadCorners(q, uv, white, edge);
                }
            }
        }
    }

    namespace
    {
        // A prism of unit height by the grid layout (on the base plane, along the +height axis)
        std::shared_ptr<Mesh> PrismMesh(const GridComponent& g)
        {
            auto& cache = s_Caches.Prisms;
            auto key = std::make_tuple((int)g.Layout, (int)g.Plane, (int)std::lround(g.CellSize.x * 1000.0f), (int)std::lround(g.CellSize.y * 1000.0f));
            auto it = cache.find(key);
            if (it != cache.end())
                return it->second;
            std::vector<glm::vec2> c;
            GridComponent origin = g;
            CellCorners(origin, { 0, 0 }, c);
            std::vector<Vertex> verts;
            std::vector<uint32_t> idx;
            auto P = [&](const glm::vec2& p, float h) { return PlaneToLocal(g, p, h); };
            const glm::vec3 up = P(glm::vec2(0.0f), 1.0f) - P(glm::vec2(0.0f), 0.0f);
            auto add = [&](const glm::vec3& pos, const glm::vec3& n, const glm::vec2& uv) {
                Vertex v{};
                v.Position = pos;
                v.Normal = n;
                v.Tangent = glm::abs(n.y) < 0.9f ? glm::normalize(glm::cross(glm::vec3(0, 1, 0), n)) : glm::vec3(1, 0, 0);
                v.TexCoords = uv;
                v.TexCoords2 = uv;
                verts.push_back(v);
                return (uint32_t)verts.size() - 1;
            };
            glm::vec2 mn(1e30f), mx(-1e30f);
            for (auto& p : c) { mn = glm::min(mn, p); mx = glm::max(mx, p); }
            auto uvOf = [&](const glm::vec2& p) { return (p - mn) / glm::max(mx - mn, glm::vec2(1e-5f)); };
            const size_t n = c.size();
            // Top and bottom faces (fan)
            uint32_t topCenter = add(P(glm::vec2(0.0f), 1.0f), up, { 0.5f, 0.5f });
            uint32_t topStart = (uint32_t)verts.size();
            for (auto& p : c) add(P(p, 1.0f), up, uvOf(p));
            uint32_t botCenter = add(P(glm::vec2(0.0f), 0.0f), -up, { 0.5f, 0.5f });
            uint32_t botStart = (uint32_t)verts.size();
            for (auto& p : c) add(P(p, 0.0f), -up, uvOf(p));
            // The vertex order is counter-clockwise in the plane. In both planes (XY: z up, XZ: y up, plane y = -z)
            // the order seen from above stays counter-clockwise: cross(a - c, b - c) = +up -> the winding is not
            // flipped.
            for (size_t i = 0; i < n; ++i)
            {
                uint32_t a = topStart + (uint32_t)i, b = topStart + (uint32_t)((i + 1) % n);
                idx.push_back(topCenter); idx.push_back(a); idx.push_back(b);
                uint32_t ba = botStart + (uint32_t)i, bb = botStart + (uint32_t)((i + 1) % n);
                idx.push_back(botCenter); idx.push_back(bb); idx.push_back(ba);
            }
            // Side faces
            for (size_t i = 0; i < n; ++i)
            {
                glm::vec2 p0 = c[i], p1 = c[(i + 1) % n];
                glm::vec2 e = p1 - p0;
                glm::vec2 out2(e.y, -e.x);       // the outward normal in counter-clockwise order
                glm::vec3 normal = glm::normalize(P(out2, 0.0f) - P(glm::vec2(0.0f), 0.0f));
                float len = glm::length(e);
                uint32_t v0 = add(P(p0, 0.0f), normal, { 0.0f, 0.0f });
                uint32_t v1 = add(P(p1, 0.0f), normal, { len, 0.0f });
                uint32_t v2 = add(P(p1, 1.0f), normal, { len, 1.0f });
                uint32_t v3 = add(P(p0, 1.0f), normal, { 0.0f, 1.0f });
                idx.insert(idx.end(), { v0, v1, v2, v0, v2, v3 });
            }
            auto mesh = std::make_shared<Mesh>(verts, idx);
            cache[key] = mesh;
            return mesh;
        }

        std::shared_ptr<Material> MaterialFor(const std::string& texture, const glm::vec4& color)
        {
            auto& cache = s_Caches.Materials;
            char key[160];
            std::snprintf(key, sizeof(key), "%d_%d_%d_%d|", (int)(color.r * 255), (int)(color.g * 255), (int)(color.b * 255), (int)(color.a * 255));
            std::string k = key + texture;
            auto it = cache.find(k);
            if (it != cache.end())
                return it->second;
            auto m = std::make_shared<Material>();
            m->Albedo = glm::vec3(color);
            m->Roughness = 0.7f;
            m->Metallic = 0.0f;
            m->AlbedoMap = TextureFor(texture);
            m->Opacity = color.a;      // a transparent tile (e.g. water, alpha 0: invisible, the sea plane below shows)
            if (color.a < 0.999f)
                m->Rendering = Material::RenderMode::Transparent;
            if (cache.size() > 2048)
                cache.clear();
            cache[k] = m;
            return m;
        }
    }

    void DrawTilemaps3D(Scene& scene)
    {
        auto view = scene.m_Registry.view<TransformComponent, TilemapComponent>();
        for (auto h : view)
        {
            auto& map = view.get<TilemapComponent>(h);
            if (!map.Render3D || map.Cells.empty() || !scene.IsEntityActive(h))
                continue;
            SyncTileAssets(map);
            static const auto s_Start3D = std::chrono::steady_clock::now();
            const double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - s_Start3D).count();
            Entity e{ h, &scene };
            const GridComponent& g = GridOf(e);
            auto mesh = PrismMesh(g);
            glm::mat4 world = WorldMatrixOf(e);
            for (const auto& [key, cell] : map.Cells)
            {
                if (cell.Tile < 0 || cell.Tile >= (int)map.Palette.size())
                    continue;
                const TileDefinition& def = map.Palette[(size_t)cell.Tile];
                glm::ivec2 c = GridKeyToCell(key);
                glm::vec3 base = PlaneToLocal(g, CellToPlane(g, c), cell.Elevation);
                float height = std::max(0.01f, def.Height);
                // Cell edges: a thin separation between the tiles (a board look)
                const float inset = map.Outline ? 0.94f : 1.0f;
                glm::vec3 scale = g.Plane == GridPlane::XZ ? glm::vec3(inset, height, inset) : glm::vec3(inset, inset, height);
                glm::mat4 m = world * glm::translate(glm::mat4(1.0f), base);
                // Cell transform: on a square cell the top face's texture rotates in quarter turns (around the prism's up
                // axis)
                if (TileTurns(cell.Transform) != 0 && g.Layout == GridLayout::Rectangle && std::abs(g.CellSize.x - g.CellSize.y) < 1e-4f)
                {
                    const glm::vec3 up = g.Plane == GridPlane::XZ ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(0.0f, 0.0f, 1.0f);
                    m = m * glm::rotate(glm::mat4(1.0f), glm::radians(90.0f * (float)TileTurns(cell.Transform)), up);
                }
                m = m * glm::scale(glm::mat4(1.0f), scale);
                int turns = 0;
                glm::vec4 color = def.Color * cell.Color * map.Tint;
                color.a *= FocusAlpha(scene, e);
                Renderer3D::DrawMesh(mesh, m, MaterialFor(ResolveTileTexture(map, c, turns, now), color));
            }
        }
    }

    void DrawEditorGizmos(Scene& scene, const std::vector<uint32_t>& selection)
    {
        std::vector<glm::vec2> corners;
        std::unordered_set<uint32_t> drawn;
        for (uint32_t id : selection)
        {
            entt::entity h = (entt::entity)id;
            if (!scene.m_Registry.valid(h))
                continue;
            Entity e{ h, &scene };
            Entity gridEntity;
            const GridComponent& g = GridOf(e, &gridEntity);
            if (!gridEntity || !g.ShowGridInEditor || !drawn.insert((uint32_t)gridEntity).second)
                continue;
            if (!e.HasComponent<GridComponent>() && !e.HasComponent<TilemapComponent>())
                continue;
            glm::mat4 world = WorldMatrixOf(e.HasComponent<TilemapComponent>() ? e : gridEntity);
            auto toWorld = [&](const glm::vec2& p) { return glm::vec3(world * glm::vec4(PlaneToLocal(g, p, 0.001f), 1.0f)); };
            const glm::vec4 col(0.45f, 0.8f, 1.0f, 0.35f);
            // So 3D tiles cover the grid (depth test); always visible in 2D
            const bool depthTested = e.HasComponent<TilemapComponent>() ? e.GetComponent<TilemapComponent>().Render3D : g.Plane == GridPlane::XZ;
            const int r = std::clamp(g.EditorGridExtent, 1, 64);
            for (int y = -r; y <= r; ++y)
                for (int x = -r; x <= r; ++x)
                {
                    CellCorners(g, { x, y }, corners);
                    for (size_t i = 0; i < corners.size(); ++i)
                        DebugDraw::Line(toWorld(corners[i]), toWorld(corners[(i + 1) % corners.size()]), col, 0.0f, depthTested);
                }
        }
    }

    void Shutdown()
    {
        s_Caches.Textures.clear();
        s_Caches.Prisms.clear();
        s_Caches.Materials.clear();
        s_OutlineFrames.clear();
    }
}
