#include "ARSurfaces.h"

#include "Core/PhysicsSystem/Physics2D/PolygonUnion.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <system_error>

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
        m_Found.clear();
        if (m_Search.valid())
            m_Search.wait();
        m_Search = {};
        m_FindTime = 0.0f;
        m_FoundAt = 0;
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
    bool SurfaceMap::SeenThrough(const Point& point, const std::vector<Plane>& planes, float above)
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
            // The lowest of the points are the ones measured too deep: the middle of all that belong to this surface
            for (int step = 0; step < 6; ++step)
            {
                float sum = 0.0f, weight = 0.0f;
                for (const Point* point : low)
                {
                    const float d = (point->Position.y - height) / 0.03f, w = point->Confidence * std::exp(-0.5f * d * d);
                    sum += w * point->Position.y;
                    weight += w;
                }
                if (weight > 1e-4f)
                    height = sum / weight;
            }
            return true;
        }
        return false;
    }

    namespace
    {
        struct Sample   // something near the ray at the height where it was seen
        {
            float Height = 0.0f, Weight = 0.0f;
            glm::vec2 Offset{ 0.0f };          // from the ray's place at that height
            uint64_t PlaneId = 0;
        };

        // The distance from a place to the outline of a plane (0 inside)
        float OutsidePlane(const Plane& plane, float x, float z)
        {
            if (InsidePlane(plane, x, z))
                return 0.0f;
            float best = 1e9f;
            const glm::vec2 p(x, z);
            const size_t n = plane.Polygon.size();
            for (size_t i = 0, j = n - 1; i < n; j = i++)
            {
                const glm::vec3 a3 = WorldPoint(plane, plane.Polygon[i]), b3 = WorldPoint(plane, plane.Polygon[j]);
                const glm::vec2 a(a3.x, a3.z), b(b3.x, b3.z), ab = b - a;
                const float t = glm::clamp(glm::dot(p - a, ab) / std::max(glm::dot(ab, ab), 1e-9f), 0.0f, 1.0f);
                best = std::min(best, glm::distance(p, a + ab * t));
            }
            return best;
        }
    }

    bool SurfaceMap::Hit(const std::vector<Plane>& planes, const glm::vec3& origin, const glm::vec3& direction, float reach, SurfaceHit& out) const
    {
        if (direction.y > -0.02f)
            return false;
        const auto at = [&origin, &direction](float height) { return origin + direction * ((height - origin.y) / direction.y); };
        // Measured with 1000 taps into recordings of ten real rooms (ARKitScenes: pictures, camera path and a laser-quality scan of the room), feature
        // points with 1 and 2.5 % depth noise and 5 % outliers: 86 % within 5 cm of the surface that is really there, before 50 %
        constexpr float kNear = 0.28f;      // m: points this near say most (more with the distance, their noise grows)
        constexpr float kAround = 1.0f;     // m: the points around a bed's middle are its seams and corners
        constexpr float kFar = 0.05f;       // the weight of those
        constexpr float kAlong = 0.6f;      // distances along the ray count less than those to its side: in the picture they are shorter
        constexpr float kOneSided = 0.5f;   // how much less a place counts with points on one side only
        constexpr float kThrough = 3.0f;    // how much a point counts that was seen through this place and lies lower
        constexpr float kEnough = 0.3f;
        const glm::vec2 heading = glm::normalize(glm::vec2(direction.x, direction.z) + glm::vec2(1e-6f, 0.0f));
        std::vector<Sample> samples;
        for (const auto& [id, point] : m_Points)
        {
            if (point.Position.y > origin.y - 0.1f)
                continue;
            const glm::vec3 p = at(point.Position.y);
            const glm::vec2 offset(point.Position.x - p.x, point.Position.z - p.z);
            const float distance = glm::distance(p, origin), r = kNear * (0.7f + 0.2f * distance);
            const float along = glm::dot(offset, heading) * kAlong, side = offset.x * heading.y - offset.y * heading.x, d2 = along * along + side * side;
            if (d2 < kAround * kAround && distance < reach * 1.5f)
                samples.push_back({ point.Position.y, point.Confidence * std::max(std::exp(-d2 / (r * r)), kFar), offset, 0 });
        }
        for (const Plane& plane : planes)
        {
            if (plane.Type != 0 || plane.Polygon.size() < 3 || plane.Position.y > origin.y - 0.1f)
                continue;
            const glm::vec3 p = at(plane.Position.y);
            const float outside = OutsidePlane(plane, p.x, p.z);
            if (outside < 0.12f)
                samples.push_back({ plane.Position.y, outside <= 0.0f ? 8.0f : 3.0f * (1.0f - outside / 0.12f), {}, plane.Id });
        }
        std::sort(samples.begin(), samples.end(), [](const Sample& a, const Sample& b) { return a.Height < b.Height; });

        // The heights with the most around them
        struct Candidate
        {
            float Height = 0.0f, Score = 0.0f;
            uint64_t PlaneId = 0;
        };
        std::vector<Candidate> candidates;
        std::vector<bool> used(samples.size(), false);
        std::vector<size_t> ends(samples.size());   // one past the last sample within the band above each
        for (size_t begin = 0, end = 0; begin < samples.size(); ++begin)
        {
            const float band = 0.045f + 0.012f * glm::distance(at(samples[begin].Height), origin);
            end = std::max(end, begin);
            while (end < samples.size() && samples[end].Height <= samples[begin].Height + band)
                ++end;
            ends[begin] = end;
        }
        std::vector<double> total(samples.size() + 1, 0.0);
        for (int round = 0; round < 6; ++round)
        {
            for (size_t i = 0; i < samples.size(); ++i)
                total[i + 1] = total[i] + (used[i] ? 0.0 : (double)samples[i].Weight);
            float best = 0.0f;
            size_t from = 0, to = 0;
            for (size_t begin = 0; begin < samples.size(); ++begin)
                if (const float sum = (float)(total[ends[begin]] - total[begin]); sum > best)
                {
                    best = sum;
                    from = begin;
                    to = ends[begin];
                }
            if (best < kEnough)
                break;
            float weight = 0.0f, height = 0.0f, planeWeight = 0.0f;
            int points = 0;
            Candidate c;
            glm::vec2 mean(0.0f);
            for (size_t i = from; i < to; ++i)
            {
                if (used[i])
                    continue;
                used[i] = true;
                weight += samples[i].Weight;
                height += samples[i].Weight * samples[i].Height;
                if (samples[i].PlaneId && samples[i].Weight > planeWeight)
                {
                    planeWeight = samples[i].Weight;
                    c.PlaneId = samples[i].PlaneId;
                    c.Height = samples[i].Height;
                }
                else if (!samples[i].PlaneId)
                {
                    mean += samples[i].Offset;
                    ++points;
                }
            }
            if (!c.PlaneId)
            {
                c.Height = height / weight;
                // The points of a wall at one height lie on a line: nothing stands on them
                mean /= (float)std::max(points, 1);
                float xx = 0.0f, xz = 0.0f, zz = 0.0f;
                for (size_t i = from; i < to; ++i)
                    if (used[i] && !samples[i].PlaneId)
                    {
                        const glm::vec2 d = samples[i].Offset - mean;
                        xx += d.x * d.x;
                        xz += d.x * d.y;
                        zz += d.y * d.y;
                    }
                const float narrow = std::sqrt(std::max(0.5f * (xx + zz) - std::sqrt(0.25f * (xx - zz) * (xx - zz) + xz * xz), 0.0f) / (float)std::max(points, 1));
                if (points < 4 || narrow < 0.05f)
                    continue;
                // The ray goes down beside a bed: the bed's points lie all on one side of it. On a surface they are on every side
                std::vector<float> angles;
                float nearest = 1.0f;
                for (size_t i = from; i < to; ++i)
                    if (used[i] && !samples[i].PlaneId)
                    {
                        nearest = std::min(nearest, glm::length(samples[i].Offset));
                        angles.push_back(std::atan2(samples[i].Offset.y, samples[i].Offset.x));
                    }
                std::sort(angles.begin(), angles.end());
                float gap = angles.front() + glm::two_pi<float>() - angles.back();
                for (size_t i = 1; i < angles.size(); ++i)
                    gap = std::max(gap, angles[i] - angles[i - 1]);
                const float open = glm::clamp((gap - 3.3f) / 1.2f, 0.0f, 1.0f) * glm::clamp((nearest - 0.04f) / 0.08f, 0.0f, 1.0f);
                weight *= 1.0f - kOneSided * open;
            }
            // What was seen through this place and lies lower: nothing is there. (A mirror image on a shiny floor lies lower too, but less speaks for it)
            const glm::vec3 p = at(c.Height);
            const float below = std::max(0.07f, 0.03f * glm::distance(p, origin));
            float through = 0.0f;
            for (const auto& [id, point] : m_Points)
            {
                if (point.Position.y > c.Height - below || point.Camera.y <= c.Height)
                    continue;
                const float t = (point.Camera.y - c.Height) / (point.Camera.y - point.Position.y);
                const glm::vec2 crossing(glm::mix(point.Camera.x, point.Position.x, t) - p.x, glm::mix(point.Camera.z, point.Position.z, t) - p.z);
                if (glm::dot(crossing, crossing) < 0.14f * 0.14f)
                    through += point.Confidence;
            }
            c.Score = weight - through * kThrough;
            if (c.Score >= kEnough)
                candidates.push_back(c);
        }
        if (!candidates.empty())
        {
            const Candidate& c = *std::max_element(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) { return a.Score < b.Score; });
            out = {};
            out.Point = at(c.Height);
            out.PlaneId = c.PlaneId;
            out.Local = true;
            out.Support = c.Score;
            if (m_Floor.Known && std::abs(c.Height - m_Floor.Height) <= kLevelBand)
            {
                // One floor, one height: two pieces next to each other do not stand at different heights
                out.Floor = true;
                out.Point = at(m_Floor.Height);
            }
            return true;
        }
        if (!m_Floor.Known || m_Floor.Height > origin.y - 0.2f)
            return false;
        // The floor goes on past the part that has been seen
        const glm::vec3 p = at(m_Floor.Height);
        if (glm::distance(glm::vec2(p.x, p.z), glm::vec2(origin.x, origin.z)) > reach)
            return false;
        out = {};
        out.Point = p;
        out.Floor = true;
        return true;
    }

    namespace
    {
        // The convex outline of points, counter-clockwise (Andrew's monotone chain)
        std::vector<glm::vec2> Hull(std::vector<glm::vec2> p)
        {
            std::sort(p.begin(), p.end(), [](const glm::vec2& a, const glm::vec2& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
            const auto turn = [](const glm::vec2& o, const glm::vec2& a, const glm::vec2& b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
            std::vector<glm::vec2> hull(2 * p.size() + 1);
            size_t k = 0;
            for (size_t i = 0; i < p.size(); ++i)
            {
                while (k >= 2 && turn(hull[k - 2], hull[k - 1], p[i]) <= 0.0f)
                    --k;
                hull[k++] = p[i];
            }
            for (size_t i = p.size() - 1, low = k + 1; i-- > 0;)
            {
                while (k >= low && turn(hull[k - 2], hull[k - 1], p[i]) <= 0.0f)
                    --k;
                hull[k++] = p[i];
            }
            hull.resize(k > 1 ? k - 1 : k);
            return hull;
        }

        constexpr uint64_t kFoundIds = 1ull << 62;   // not an address and not a number a device gives
    }

    // The surfaces the feature points show: many of them at one height, next to each other, spread in both directions, nothing seen through them. A phone
    // reports its first plane after several seconds of walking around, on some floors none at all
    std::vector<Plane> SurfaceMap::FindInPoints(const std::vector<Point>& all, const std::vector<Plane>& planes, const glm::vec3& camera)
    {
        constexpr float kBand = 0.035f, kCell = 0.25f, kBin = 0.01f;
        std::vector<const Point*> points;
        float lowest = 1e9f, highest = -1e9f;
        for (const Point& point : all)
            if (point.Confidence >= 0.25f && point.Position.y < point.Camera.y - 0.15f && point.Position.y < camera.y - 0.15f &&
                !SeenThrough(point, planes, kClearlyBelow))
            {
                points.push_back(&point);
                lowest = std::min(lowest, point.Position.y);
                highest = std::max(highest, point.Position.y);
            }
        std::vector<Plane> found;
        std::vector<bool> used(points.size(), false);
        if (points.size() >= 12 && highest - lowest < 6.0f)
        {
            const size_t bins = (size_t)((highest - lowest) / kBin) + 1;
            const int reach = (int)std::lround(kBand / kBin);
            std::vector<bool> tried(bins, false);
            for (int round = 0; round < 14; ++round)
            {
                std::vector<float> histogram(bins, 0.0f);
                for (size_t i = 0; i < points.size(); ++i)
                    if (!used[i])
                        histogram[std::min((size_t)((points[i]->Position.y - lowest) / kBin), bins - 1)] += points[i]->Confidence;
                float best = 0.0f;
                size_t at = 0;
                for (size_t b = 0; b < bins; ++b)
                {
                    float sum = 0.0f;
                    for (int d = -reach; d <= reach; ++d)
                        if ((int)b + d >= 0 && (int)b + d < (int)bins)
                            sum += histogram[(size_t)((int)b + d)];
                    if (!tried[b] && sum > best)
                    {
                        best = sum;
                        at = b;
                    }
                }
                if (best < 4.0f)
                    break;
                for (int d = -reach; d <= reach; ++d)
                    if ((int)at + d >= 0 && (int)at + d < (int)bins)
                        tried[(size_t)((int)at + d)] = true;
                const float level = lowest + ((float)at + 0.5f) * kBin;
                // Neighbours belong together
                std::unordered_map<int64_t, std::vector<size_t>> cells;
                const auto cell = [](int x, int z) { return ((int64_t)x << 32) ^ (int64_t)(uint32_t)z; };
                for (size_t i = 0; i < points.size(); ++i)
                    if (!used[i] && std::abs(points[i]->Position.y - level) <= kBand)
                        cells[cell((int)std::floor(points[i]->Position.x / kCell), (int)std::floor(points[i]->Position.z / kCell))].push_back(i);
                std::unordered_map<int64_t, bool> seen;
                for (const auto& [start, unused] : cells)
                {
                    if (seen[start])
                        continue;
                    std::vector<int64_t> open{ start };
                    std::vector<size_t> group;
                    seen[start] = true;
                    while (!open.empty())
                    {
                        const int64_t c = open.back();
                        open.pop_back();
                        const auto& here = cells[c];
                        group.insert(group.end(), here.begin(), here.end());
                        const int x = (int)(c >> 32), z = (int)(uint32_t)(c & 0xffffffffll);
                        for (int dx = -1; dx <= 1; ++dx)
                            for (int dz = -1; dz <= 1; ++dz)
                                if (const int64_t n = cell(x + dx, z + dz); cells.count(n) && !seen[n])
                                {
                                    seen[n] = true;
                                    open.push_back(n);
                                }
                    }
                    if (group.size() < 12)
                        continue;
                    std::vector<glm::vec2> places;
                    float height = 0.0f, weight = 0.0f;
                    glm::vec2 mean(0.0f);
                    constexpr float kFine = 0.15f;
                    std::unordered_map<int64_t, int> count;
                    for (const size_t i : group)
                        ++count[cell((int)std::floor(points[i]->Position.x / kFine), (int)std::floor(points[i]->Position.z / kFine))];
                    for (const size_t i : group)
                    {
                        const glm::vec2 p(points[i]->Position.x, points[i]->Position.z);
                        // A single point far from the others does not pull the outline out
                        int near = 0;
                        const int x = (int)std::floor(p.x / kFine), z = (int)std::floor(p.y / kFine);
                        for (int dx = -1; dx <= 1 && near < 4; ++dx)
                            for (int dz = -1; dz <= 1; ++dz)
                                if (const auto it = count.find(cell(x + dx, z + dz)); it != count.end())
                                    near += it->second;
                        if (near < 4)
                            continue;
                        places.push_back(p);
                        mean += p;
                        height += points[i]->Confidence * points[i]->Position.y;
                        weight += points[i]->Confidence;
                    }
                    if (places.size() < 12 || weight < 4.0f)
                        continue;
                    mean /= (float)places.size();
                    height /= weight;
                    float xx = 0.0f, xz = 0.0f, zz = 0.0f;
                    for (const glm::vec2& p : places)
                    {
                        const glm::vec2 d = p - mean;
                        xx += d.x * d.x;
                        xz += d.x * d.y;
                        zz += d.y * d.y;
                    }
                    const float narrow = std::sqrt(std::max(0.5f * (xx + zz) - std::sqrt(0.25f * (xx - zz) * (xx - zz) + xz * xz), 0.0f) / (float)places.size());
                    if (narrow < 0.09f)
                        continue;
                    Plane plane;
                    plane.Estimated = true;
                    plane.Position = { mean.x, height, mean.y };
                    plane.Polygon = Hull(places);
                    for (glm::vec2& v : plane.Polygon)
                        v -= mean;
                    if (PlaneArea(plane) < 0.08f)
                        continue;
                    // Is it a surface, or things of all heights? What lies under it cannot be seen through it
                    float on = 0.0f, off = 0.0f, through = 0.0f;
                    glm::vec2 low(1e9f), high(-1e9f);
                    for (const glm::vec2& p : places)
                    {
                        low = glm::min(low, p);
                        high = glm::max(high, p);
                    }
                    const auto inside = [&](float x, float z) { return x >= low.x && x <= high.x && z >= low.y && z <= high.y && InsidePlane(plane, x, z); };
                    for (const Point& point : all)
                    {
                        const float dy = point.Position.y - height;
                        if (std::abs(dy) < 0.16f && inside(point.Position.x, point.Position.z))
                            (std::abs(dy) <= kBand + 0.01f ? on : off) += point.Confidence * (dy > 0.0f ? 0.5f : 1.0f);
                        if (dy < -0.08f && point.Camera.y > height)
                        {
                            const float t = (point.Camera.y - height) / (point.Camera.y - point.Position.y);
                            if (inside(glm::mix(point.Camera.x, point.Position.x, t), glm::mix(point.Camera.z, point.Position.z, t)))
                                through += point.Confidence;
                        }
                    }
                    if (off > on * 0.6f || through > on * 0.6f)
                        continue;
                    for (const size_t i : group)
                        used[i] = true;
                    found.push_back(std::move(plane));
                }
            }
        }
        return found;
    }

    void SurfaceMap::TakeFound(std::vector<Plane> found)
    {
        // The same surface keeps its number
        std::vector<bool> taken(m_Found.size(), false);
        for (Plane& plane : found)
        {
            size_t best = m_Found.size();
            float nearest = 0.8f;
            for (size_t i = 0; i < m_Found.size(); ++i)
            {
                const float d = glm::distance(plane.Position, m_Found[i].Position);
                if (!taken[i] && std::abs(plane.Position.y - m_Found[i].Position.y) < 0.08f && d < nearest)
                {
                    nearest = d;
                    best = i;
                }
            }
            if (best < m_Found.size())
            {
                taken[best] = true;
                plane.Id = m_Found[best].Id;
                plane.Position.y = glm::mix(m_Found[best].Position.y, plane.Position.y, 0.5f);   // without steps
            }
            else
                plane.Id = kFoundIds | m_NextFound++;
        }
        m_Found = std::move(found);
    }

    // Those the device has no plane for
    void SurfaceMap::AddFound(std::vector<Plane>& planes) const
    {
        const size_t own = planes.size();
        for (const Plane& plane : m_Found)
        {
            bool known = false;
            for (size_t i = 0; i < own && !known; ++i)
            {
                if (planes[i].Type != 0 || std::abs(planes[i].Position.y - plane.Position.y) > 0.12f)
                    continue;
                int inside = InsidePlane(planes[i], plane.Position.x, plane.Position.z) ? (int)plane.Polygon.size() : 0;
                for (const glm::vec2& v : plane.Polygon)
                    inside += InsidePlane(planes[i], plane.Position.x + v.x, plane.Position.z + v.y) ? 1 : 0;
                known = inside * 2 > (int)plane.Polygon.size();
            }
            if (known)
                continue;
            Plane& added = planes.emplace_back(plane);
            added.Label = m_Floor.Known && std::abs(added.Position.y - m_Floor.Height) <= kLevelBand ? SurfaceLabel::Floor : SurfaceLabel::Raised;
            if (added.Label == SurfaceLabel::Floor)
                added.Position.y = m_Floor.Height;
            glm::vec2 low(1e9f), high(-1e9f);
            for (const glm::vec2& v : added.Polygon)
            {
                low = glm::min(low, v);
                high = glm::max(high, v);
            }
            added.ExtentX = high.x - low.x;
            added.ExtentZ = high.y - low.y;
        }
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
        std::erase_if(planes, [](const Plane& plane) { return plane.Estimated; });   // those of the last call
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

        m_FindTime -= seconds;
        if (m_Search.valid() && m_Search.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            TakeFound(m_Search.get());
        if (m_FindTime <= 0.0f && m_FoundAt != m_Round && !m_Search.valid())
        {
            m_FindTime = 0.35f;
            m_FoundAt = m_Round;
            std::vector<Point> points;
            points.reserve(m_Points.size());
            for (const auto& [id, point] : m_Points)
                points.push_back(point);
            try
            {
                m_Search = std::async(std::launch::async, [points = std::move(points), planes, camera] { return FindInPoints(points, planes, camera); });
            }
            catch (const std::system_error&)   // no thread to be had now
            {
            }
        }
        AddFound(planes);
        if (!found && m_Floor.Known)
        {
            Level level;
            for (size_t i = 0; i < planes.size(); ++i)
                if (planes[i].Estimated && planes[i].Label == SurfaceLabel::Floor)
                    level.Planes.push_back(i);
            if (!level.Planes.empty())
                SetOutline(planes, level);
        }
    }
}
