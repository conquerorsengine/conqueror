#pragma once

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// Splits a simple (non-self-intersecting) polygon into triangles by ear clipping; the winding does not matter. The
// triangles are counter-clockwise. For the Sprite Shape fill and the concave Polygon Collider 2D.
namespace Conqueror::Triangulate2D
{
    inline float SignedArea(const std::vector<glm::vec2>& p)
    {
        float a = 0.0f;
        for (size_t i = 0, n = p.size(); i < n; ++i)
        {
            const glm::vec2& u = p[i];
            const glm::vec2& v = p[(i + 1) % n];
            a += u.x * v.y - v.x * u.y;
        }
        return a * 0.5f;
    }

    inline bool IsConvex(const std::vector<glm::vec2>& p)
    {
        const size_t n = p.size();
        if (n < 3)
            return false;
        int sign = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const glm::vec2 a = p[(i + 1) % n] - p[i], b = p[(i + 2) % n] - p[(i + 1) % n];
            const float c = a.x * b.y - a.y * b.x;
            if (std::abs(c) < 1e-9f)
                continue;
            const int s = c > 0.0f ? 1 : -1;
            if (sign == 0) sign = s;
            else if (s != sign) return false;
        }
        return true;
    }

    // out: triangle vertex indices (3 each). False on failure (a self-intersecting polygon); what was found
    // until then stays
    inline bool Triangulate(const std::vector<glm::vec2>& p, std::vector<uint32_t>& out)
    {
        out.clear();
        const size_t n = p.size();
        if (n < 3)
            return false;
        std::vector<uint32_t> v(n);
        const bool ccw = SignedArea(p) >= 0.0f;
        for (size_t i = 0; i < n; ++i)
            v[i] = (uint32_t)(ccw ? i : n - 1 - i);
        auto cross = [](const glm::vec2& a, const glm::vec2& b, const glm::vec2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
        auto inside = [&](const glm::vec2& q, const glm::vec2& a, const glm::vec2& b, const glm::vec2& c) {
            return cross(a, b, q) >= 0.0f && cross(b, c, q) >= 0.0f && cross(c, a, q) >= 0.0f;
        };
        size_t guard = 0;
        bool touching = true;      // a corner on the edge of an ear is in the way
        while (v.size() > 3 && guard++ < n * n + 16)
        {
            bool clipped = false;
            for (size_t i = 0; i < v.size(); ++i)
            {
                const size_t ia = (i + v.size() - 1) % v.size(), ib = i, ic = (i + 1) % v.size();
                const glm::vec2& a = p[v[ia]];
                const glm::vec2& b = p[v[ib]];
                const glm::vec2& c = p[v[ic]];
                if (cross(a, b, c) <= 1e-12f)
                    continue;   // reflex vertex
                bool ear = true;
                for (size_t j = 0; j < v.size() && ear; ++j)
                {
                    if (j == ia || j == ib || j == ic)
                        continue;
                    const glm::vec2& q = p[v[j]];
                    if (q == a || q == b || q == c)
                        continue;
                    if (touching ? inside(q, a, b, c) : cross(a, b, q) > 0.0f && cross(b, c, q) > 0.0f && cross(c, a, q) > 0.0f)
                        ear = false;
                }
                if (!ear)
                    continue;
                out.push_back(v[ia]);
                out.push_back(v[ib]);
                out.push_back(v[ic]);
                v.erase(v.begin() + (std::ptrdiff_t)ib);
                clipped = true;
                touching = true;
                break;
            }
            if (!clipped && !touching)
                return false;
            if (!clipped)
                touching = false;
        }
        if (v.size() == 3)
        {
            out.push_back(v[0]);
            out.push_back(v[1]);
            out.push_back(v[2]);
        }
        return true;
    }

    inline bool Contains(const std::vector<glm::vec2>& loop, const glm::vec2& p)
    {
        bool in = false;
        for (size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
            if ((loop[i].y > p.y) != (loop[j].y > p.y) && p.x < (loop[j].x - loop[i].x) * (p.y - loop[i].y) / (loop[j].y - loop[i].y) + loop[i].x)
                in = !in;
        return in;
    }

    // Several outlines at once: one that lies inside another and runs the other way round is a hole in it. points: the corners the triangles (counter-clockwise)
    // are made of. A hole is joined to its outline by a cut, then it is one polygon
    inline bool TriangulateLoops(const std::vector<std::vector<glm::vec2>>& loops, std::vector<glm::vec2>& points, std::vector<uint32_t>& out)
    {
        points.clear();
        out.clear();
        const size_t n = loops.size();
        std::vector<float> area(n);
        std::vector<size_t> owner(n, n);
        for (size_t i = 0; i < n; ++i)
            area[i] = loops[i].size() >= 3 ? SignedArea(loops[i]) : 0.0f;
        for (size_t i = 0; i < n; ++i)
            for (size_t j = 0; j < n; ++j)
                if (i != j && area[i] * area[j] < 0.0f && std::abs(area[j]) > std::abs(area[i]) && (owner[i] == n || std::abs(area[j]) < std::abs(area[owner[i]])) &&
                    Contains(loops[j], loops[i][0]))
                    owner[i] = j;
        // What lies in a hole and runs like the outline around the hole is a piece of its own
        std::vector<size_t> order(n);
        for (size_t i = 0; i < n; ++i)
            order[i] = i;
        std::sort(order.begin(), order.end(), [&area](size_t a, size_t b) { return std::abs(area[a]) > std::abs(area[b]); });
        for (const size_t i : order)
            if (owner[i] != n && owner[owner[i]] != n)
                owner[i] = n;
        bool ok = true;
        std::vector<uint32_t> triangles;
        for (size_t i = 0; i < n; ++i)
        {
            if (area[i] == 0.0f || owner[i] != n)
                continue;
            std::vector<glm::vec2> outline = loops[i];
            if (area[i] < 0.0f)
                std::reverse(outline.begin(), outline.end());
            std::vector<std::vector<glm::vec2>> holes;
            for (size_t j = 0; j < n; ++j)
                if (owner[j] == i)
                {
                    std::vector<glm::vec2>& hole = holes.emplace_back(loops[j]);
                    if (area[j] > 0.0f)
                        std::reverse(hole.begin(), hole.end());
                    std::rotate(hole.begin(), std::max_element(hole.begin(), hole.end(), [](const glm::vec2& a, const glm::vec2& b) { return a.x < b.x; }), hole.end());
                }
            std::sort(holes.begin(), holes.end(), [](const auto& a, const auto& b) { return a[0].x > b[0].x; });
            for (const std::vector<glm::vec2>& hole : holes)
            {
                // To the right of the hole's rightmost corner: the edge of the outline that is met first, and the corner of it (or one in between) that is seen
                const glm::vec2 from = hole[0];
                float met = 1e30f;
                size_t to = outline.size();
                for (size_t k = 0; k < outline.size(); ++k)
                {
                    const glm::vec2 &a = outline[k], &b = outline[(k + 1) % outline.size()];
                    if (a.y > from.y || b.y <= from.y)     // the inside is on the left of an edge: only those that go up are met from the inside (a cut is there both ways)
                        continue;
                    const float x = a.x + (b.x - a.x) * (from.y - a.y) / (b.y - a.y);
                    if (x >= from.x && x < met)
                    {
                        met = x;
                        to = a.x > b.x ? k : (k + 1) % outline.size();
                    }
                }
                if (to == outline.size())
                    continue;
                const auto cross = [](const glm::vec2& a, const glm::vec2& b, const glm::vec2& c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); };
                glm::vec2 a = from, b(met, from.y), c = outline[to];
                if (cross(a, b, c) < 0.0f)
                    std::swap(b, c);
                float best = 1e30f;
                const glm::vec2 corner = outline[to];
                for (size_t k = 0; k < outline.size(); ++k)
                {
                    const glm::vec2& q = outline[k];
                    if (q == corner || q.x < from.x || cross(a, b, q) < 0.0f || cross(b, c, q) < 0.0f || cross(c, a, q) < 0.0f)
                        continue;
                    // A corner where a cut begins is there twice: the one whose inner side faces the hole
                    const glm::vec2 &before = outline[(k + outline.size() - 1) % outline.size()], &after = outline[(k + 1) % outline.size()];
                    const bool one = cross(before, q, from) >= 0.0f, two = cross(q, after, from) >= 0.0f;
                    if (cross(before, q, after) >= 0.0f ? !(one && two) : !(one || two))
                        continue;
                    const float steep = std::abs(q.y - from.y) / std::max(q.x - from.x, 1e-9f);
                    if (steep < best)
                    {
                        best = steep;
                        to = k;
                    }
                }
                std::vector<glm::vec2> joined(outline.begin(), outline.begin() + (std::ptrdiff_t)to + 1);
                joined.insert(joined.end(), hole.begin(), hole.end());
                joined.push_back(hole[0]);
                joined.insert(joined.end(), outline.begin() + (std::ptrdiff_t)to, outline.end());
                outline.swap(joined);
            }
            ok = Triangulate(outline, triangles) && ok;
            const auto first = (uint32_t)points.size();
            points.insert(points.end(), outline.begin(), outline.end());
            for (const uint32_t t : triangles)
                out.push_back(first + t);
        }
        return ok;
    }
}
