#include "ARSurfaces.h"

#include "Core/PhysicsSystem/Physics2D/PolygonUnion.h"

#include <algorithm>
#include <cmath>

namespace Conqueror::ARCore
{
    namespace
    {
        constexpr size_t kMaxPoints = 6000;
        constexpr float kLevelBand = 0.07f;        // planes this near in height are one surface (ARCore finds a floor in several pieces)
        constexpr float kSmallestFloor = 0.12f;    // m2: a smaller piece is not trusted yet
        constexpr float kClearlyBelow = 0.12f;     // m: the noise of the points is a few centimetres
        constexpr float kSettleTime = 0.35f;       // s

        glm::vec3 WorldPoint(const Plane& plane, const glm::vec2& v) { return plane.Position + plane.Rotation * glm::vec3(v.x, 0.0f, v.y); }

        uint64_t Mix(uint64_t h, uint64_t v) { return (h ^ v) * 1099511628211ull; }
    }

    float PlaneArea(const Plane& plane)
    {
        const size_t n = plane.Polygon.size();
        if (n < 3)
            return 0.0f;
        float area = 0.0f;
        for (size_t i = 0, j = n - 1; i < n; j = i++)
            area += plane.Polygon[j].x * plane.Polygon[i].y - plane.Polygon[i].x * plane.Polygon[j].y;
        return std::abs(area) * 0.5f;
    }

    bool InsidePlane(const Plane& plane, float x, float z)
    {
        bool inside = false;
        const size_t n = plane.Polygon.size();
        for (size_t i = 0, j = n - 1; i < n; j = i++)
        {
            const glm::vec3 a = WorldPoint(plane, plane.Polygon[i]), b = WorldPoint(plane, plane.Polygon[j]);
            if ((a.z > z) != (b.z > z) && x < (b.x - a.x) * (z - a.z) / (b.z - a.z) + a.x)
                inside = !inside;
        }
        return inside;
    }

    void SurfaceMap::Reset()
    {
        m_Points.clear();
        m_Floor = {};
        m_Round = 0;
        m_CandidateTime = 0.0f;
        m_OutlineOf = 0;
    }

    void SurfaceMap::AddPoints(const float* xyzc, const int32_t* ids, int count, const glm::vec3& camera)
    {
        ++m_Round;
        for (int i = 0; i < count; ++i)
        {
            const float* p = xyzc + (size_t)i * 4;
            if (p[3] < 0.2f || !std::isfinite(p[0] + p[1] + p[2]))
                continue;
            const glm::vec3 at(p[0], p[1], p[2]);
            if (glm::distance(at, camera) > 6.0f)   // far points: their depth is a guess
                continue;
            m_Points[ids ? ids[i] : (int32_t)i] = { at, camera, p[3], m_Round };
        }
        if (m_Points.size() > kMaxPoints)
        {
            // The oldest half goes
            std::vector<uint32_t> seen;
            seen.reserve(m_Points.size());
            for (const auto& [id, point] : m_Points)
                seen.push_back(point.Seen);
            std::nth_element(seen.begin(), seen.begin() + (std::ptrdiff_t)(seen.size() / 2), seen.end());
            const uint32_t limit = seen[seen.size() / 2];
            for (auto it = m_Points.begin(); it != m_Points.end();)
                it = it->second.Seen < limit ? m_Points.erase(it) : std::next(it);
        }
    }

    // Does the line from the camera to the point go through a surface facing up that lies above it (by more than "above")?
    bool SurfaceMap::SeenThrough(const Point& point, const std::vector<Plane>& planes, float above) const
    {
        for (const Plane& plane : planes)
        {
            const float y = plane.Position.y;
            if (plane.Type != 0 || y < point.Position.y + above || point.Camera.y <= y)
                continue;
            const float t = (point.Camera.y - y) / (point.Camera.y - point.Position.y);
            const glm::vec3 at = glm::mix(point.Camera, point.Position, t);
            if (InsidePlane(plane, at.x, at.z))
                return true;
        }
        return false;
    }

    // No plane for the floor yet (a carpet without a pattern gives few points): since "down" is known, twenty points spread over a patch at
    // one height are enough for its height. A wall's points at one height lie on a line, they do not count
    bool SurfaceMap::EstimateFromPoints(const std::vector<Plane>& planes, const glm::vec3& camera, float& height) const
    {
        std::vector<const Point*> low;
        for (const auto& [id, point] : m_Points)
            if (point.Confidence >= 0.3f && point.Position.y < camera.y - 0.4f && !SeenThrough(point, planes, kClearlyBelow))
                low.push_back(&point);
        if (low.size() < 20)
            return false;
        std::sort(low.begin(), low.end(), [](const Point* a, const Point* b) { return a->Position.y < b->Position.y; });
        size_t end = 0;
        for (size_t begin = 0; begin < low.size(); ++begin)
        {
            end = std::max(end, begin);
            while (end < low.size() && low[end]->Position.y <= low[begin]->Position.y + 0.04f)
                ++end;
            const size_t n = end - begin;
            if (n < 20)
                continue;
            glm::vec2 mean(0.0f);
            float y = 0.0f;
            for (size_t i = begin; i < end; ++i)
            {
                mean += glm::vec2(low[i]->Position.x, low[i]->Position.z);
                y += low[i]->Position.y;
            }
            mean /= (float)n;
            float xx = 0.0f, xz = 0.0f, zz = 0.0f;
            for (size_t i = begin; i < end; ++i)
            {
                const glm::vec2 d = glm::vec2(low[i]->Position.x, low[i]->Position.z) - mean;
                xx += d.x * d.x;
                xz += d.x * d.y;
                zz += d.y * d.y;
            }
            xx /= (float)n;
            xz /= (float)n;
            zz /= (float)n;
            // The spread along the narrow direction of the patch
            const float narrow = std::sqrt(std::max(0.5f * (xx + zz) - std::sqrt(0.25f * (xx - zz) * (xx - zz) + xz * xz), 0.0f));
            if (narrow < 0.12f)
                continue;
            height = y / (float)n;
            return true;
        }
        return false;
    }

    void SurfaceMap::SetOutline(const std::vector<Plane>& planes, const Level& level)
    {
        // The union of the floor's pieces: their overlap was drawn twice, at two heights
        uint64_t signature = 1469598103934665603ull;
        std::vector<std::vector<glm::vec2>> pieces;
        for (const size_t i : level.Planes)
        {
            auto& piece = pieces.emplace_back();
            for (const glm::vec2& v : planes[i].Polygon)
            {
                const glm::vec3 p = WorldPoint(planes[i], v);
                piece.emplace_back(p.x, p.z);
                signature = Mix(Mix(signature, (uint64_t)(int64_t)std::lround(p.x * 200.0f)), (uint64_t)(int64_t)std::lround(p.z * 200.0f));
            }
        }
        if (signature == m_OutlineOf)
            return;
        m_OutlineOf = signature;
        m_Floor.Outline.clear();
        if (pieces.size() == 1)
            m_Floor.Outline = pieces;
        else
        {
            // Holes are parts nobody has looked at yet: they belong to the floor
            for (auto& loop : PolygonUnion::Build(pieces, 0.03f, false).Loops)
                if (PolygonUnion::SignedArea(loop) > 0.02f)
                    m_Floor.Outline.push_back(std::move(loop));
        }
        m_Floor.Area = 0.0f;
        for (const auto& loop : m_Floor.Outline)
            m_Floor.Area += std::abs(PolygonUnion::SignedArea(loop));
        ++m_Floor.Version;
    }

    void SurfaceMap::Update(std::vector<Plane>& planes, const glm::vec3& camera, float seconds)
    {
        // The surfaces facing up below the device, lowest first
        std::vector<size_t> up;
        for (size_t i = 0; i < planes.size(); ++i)
        {
            Plane& plane = planes[i];
            plane.Label = plane.Type == 2 ? SurfaceLabel::Wall : plane.Type == 1 ? (plane.Position.y > camera.y ? SurfaceLabel::Ceiling : SurfaceLabel::Other)
                                                                                 : SurfaceLabel::Raised;
            if (plane.Type == 0 && plane.Polygon.size() >= 3 && plane.Position.y < camera.y - 0.2f)
                up.push_back(i);
        }
        std::sort(up.begin(), up.end(), [&planes](size_t a, size_t b) { return planes[a].Position.y < planes[b].Position.y; });
        std::vector<Level> levels;
        for (const size_t i : up)
        {
            const float area = std::max(PlaneArea(planes[i]), 1e-4f), y = planes[i].Position.y;
            if (levels.empty() || y - levels.back().Height > kLevelBand)
                levels.emplace_back();
            Level& level = levels.back();
            level.Height = (level.Height * level.Area + y * area) / (level.Area + area);
            level.Area += area;
            level.Planes.push_back(i);
        }

        const Level* floor = nullptr;
        bool disproved = false;   // what was taken for the floor so far is a bed, a table or a mirror image
        const auto disprove = [this, &disproved](const Level& level) {
            disproved = disproved || (m_Floor.Known && std::abs(level.Height - m_Floor.Height) <= kLevelBand);
        };
        for (const Level& level : levels)
        {
            const bool named = std::any_of(level.Planes.begin(), level.Planes.end(), [&planes](size_t i) { return planes[i].Hint == SurfaceLabel::Floor; });
            const bool other = std::any_of(level.Planes.begin(), level.Planes.end(), [&planes](size_t i) { return planes[i].Hint == SurfaceLabel::Raised; });
            if (named)
            {
                floor = &level;
                break;
            }
            if (other)
                disprove(level);
            if (other || level.Area < kSmallestFloor)
                continue;
            int on = 0, mirrored = 0, below = 0;
            for (const auto& [id, point] : m_Points)
            {
                if (point.Confidence < 0.3f)
                    continue;
                const float dy = point.Position.y - level.Height;
                if (std::abs(dy) <= 0.05f)
                {
                    ++on;
                    if (SeenThrough(point, planes, kClearlyBelow))
                        ++mirrored;
                }
                else if (dy < -kClearlyBelow && !SeenThrough(point, planes, kClearlyBelow * 0.5f))
                    ++below;
            }
            // Seen only through a surface above it: that one's mirror image
            if (on >= 8 && mirrored * 10 >= on * 7)
            {
                disprove(level);
                continue;
            }
            // Something lower beside it: a bed, a table
            if (below >= 12 && below * 7 > on)
            {
                disprove(level);
                continue;
            }
            floor = &level;
            break;
        }

        float height = 0.0f;
        const bool found = floor != nullptr;
        bool estimated = false;
        if (found)
            height = floor->Height;
        else if (!m_Floor.Known || m_Floor.Estimated || disproved)
            estimated = EstimateFromPoints(planes, camera, height);
        if (found || estimated)
        {
            const bool same = m_Floor.Known && std::abs(height - m_Floor.Height) <= kLevelBand;
            if (same)
            {
                // The found height settles while the device moves: follow it without steps
                m_Floor.Height = glm::mix(m_Floor.Height, height, 1.0f - std::exp(-seconds * 4.0f));
                m_Floor.Estimated = estimated;
                m_CandidateTime = 0.0f;
            }
            else
            {
                if (m_CandidateTime <= 0.0f || std::abs(height - m_Candidate) > kLevelBand)
                    m_CandidateTime = 0.0f;
                m_Candidate = height;
                m_CandidateTime += std::max(seconds, 1e-4f);
                if (m_CandidateTime >= (estimated ? kSettleTime * 3.0f : kSettleTime))
                {
                    m_Floor.Known = true;
                    m_Floor.Estimated = estimated;
                    m_Floor.Height = height;
                    m_Floor.Outline.clear();
                    m_Floor.Area = 0.0f;
                    ++m_Floor.Version;
                    m_OutlineOf = 0;
                    m_CandidateTime = 0.0f;
                }
            }
        }
        if (found && m_Floor.Known && std::abs(floor->Height - m_Floor.Height) <= kLevelBand)
        {
            for (const size_t i : floor->Planes)
                planes[i].Label = SurfaceLabel::Floor;
            SetOutline(planes, *floor);
        }
        else if (m_Floor.Known)
            // Remembered, not seen now: planes that come back at its height are the floor again
            for (const size_t i : up)
                if (std::abs(planes[i].Position.y - m_Floor.Height) <= kLevelBand)
                    planes[i].Label = SurfaceLabel::Floor;
    }
}
