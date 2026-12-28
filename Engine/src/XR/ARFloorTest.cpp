#include "ARFloor.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <random>

// A room as phones see it, drawn here ray by ray: a patterned carpet, a wardrobe with a mirror in its door, a bed, a box on the carpet. The floor search
// gets the pictures of a hand that moves the phone through it. The carpet has to be found, the mirror's carpet, the doors, the bed and the box must not
namespace Conqueror::ARCore
{
    namespace
    {
        enum What { Carpet = 0, Mirror, Doors, Bed, Box, Other, Kinds };

        float Noise(float x, float z, uint32_t seed)
        {
            const auto cell = [seed](int cx, int cz) {
                uint32_t h = (uint32_t)cx * 374761393u + (uint32_t)cz * 668265263u + seed * 2246822519u;
                h = (h ^ (h >> 13)) * 1274126177u;
                return (float)((h ^ (h >> 16)) & 1023u) / 1023.0f;
            };
            const int cx = (int)std::floor(x), cz = (int)std::floor(z);
            const float fx = x - (float)cx, fz = z - (float)cz;
            return glm::mix(glm::mix(cell(cx, cz), cell(cx + 1, cz), fx), glm::mix(cell(cx, cz + 1), cell(cx + 1, cz + 1), fx), fz);
        }

        struct Room
        {
            bool Plain = false;      // a carpet with little pattern

            float CarpetGrey(float x, float z) const
            {
                const float rough = Noise(x * 9.0f, z * 9.0f, 1) * 0.55f + Noise(x * 31.0f, z * 31.0f, 2) * 0.3f + Noise(x * 80.0f, z * 80.0f, 3) * 0.15f;
                return Plain ? 118.0f + 26.0f * rough : 45.0f + 165.0f * rough;
            }

            // The first thing on a ray, its brightness and its distance
            What Trace(const glm::vec3& o, const glm::vec3& d, float& grey, float& distance, bool mirrored = false) const
            {
                What what = Other;
                distance = 1e9f;
                grey = 200.0f;
                const auto nearer = [&](float t, What w, float g) {
                    if (t > 1e-3f && t < distance)
                    {
                        distance = t;
                        what = w;
                        grey = g;
                    }
                };
                if (d.y < -1e-5f)
                {
                    const float t = -o.y / d.y;
                    const glm::vec3 p = o + d * t;
                    if (std::abs(p.x) < 2.4f && p.z > -3.0f && p.z < 2.5f)
                        nearer(t, Carpet, CarpetGrey(p.x, p.z));
                }
                const auto wall = [&](int axis, float at, float shade) {
                    if (std::abs(d[axis]) < 1e-6f)
                        return;
                    const float t = (at - o[axis]) / d[axis];
                    const glm::vec3 p = o + d * t;
                    if (p.y < 0.0f || p.y > 2.5f)
                        return;
                    nearer(t, axis == 2 && at < 0.0f ? Doors : Other, shade + 10.0f * Noise(p.y * 5.0f + (float)axis, (axis == 0 ? p.z : p.x) * 5.0f, 7));
                };
                wall(2, -3.0f, 205.0f);
                wall(2, 2.5f, 170.0f);
                wall(0, -2.4f, 185.0f);
                wall(0, 2.4f, 180.0f);
                const auto box = [&](const glm::vec3& low, const glm::vec3& high, What w, float base, float detail, uint32_t seed) {
                    float in = -1e9f, out = 1e9f;
                    int side = 0;
                    for (int i = 0; i < 3; ++i)
                    {
                        if (std::abs(d[i]) < 1e-7f)
                        {
                            if (o[i] < low[i] || o[i] > high[i])
                                return;
                            continue;
                        }
                        float a = (low[i] - o[i]) / d[i], b = (high[i] - o[i]) / d[i];
                        if (a > b)
                            std::swap(a, b);
                        if (a > in)
                        {
                            in = a;
                            side = i;
                        }
                        out = std::min(out, b);
                    }
                    if (in > out || in <= 0.0f)
                        return;
                    const glm::vec3 p = o + d * in;
                    const float u = side == 0 ? p.z : p.x, v = side == 1 ? p.z : p.y;
                    nearer(in, w, base + detail * Noise(u * 14.0f, v * 14.0f, seed));
                };
                box({ 0.95f, 0.0f, -3.0f }, { 2.4f, 0.45f, -0.9f }, Bed, 120.0f, 90.0f, 11);
                box({ -1.35f, 0.0f, -1.9f }, { -0.95f, 0.13f, -1.6f }, Box, 90.0f, 50.0f, 13);
                if (what == Doors && !mirrored)
                {
                    const glm::vec3 p = o + d * distance;
                    if (p.x > -1.0f && p.x < -0.2f && p.y > 0.3f && p.y < 1.4f)
                    {
                        float beyond = 0.0f;
                        if (p.x < -0.98f || p.x > -0.22f || p.y < 0.32f || p.y > 1.38f)
                            grey = 40.0f;      // the frame
                        else
                            Trace(p + glm::vec3(0.0f, 0.0f, 0.002f), { d.x, d.y, -d.z }, grey, beyond, true);
                        what = Mirror;
                    }
                }
                return what;
            }
        };
    }

    bool FloorSelfTest(std::string& report)
    {
        bool ok = true;
        // stretch: the device thinks it moved that much farther, the pictures then see the floor too low; the planes and points give its height (at first wrong)
        const auto run = [&](const char* name, bool plain, bool portrait, float mostOf, uint32_t seed, float stretch = 1.0f) {
            Room room;
            room.Plain = plain;
            FloorFinder finder;
            std::mt19937 random(seed);
            std::normal_distribution<float> normal;
            const int width = portrait ? 240 : 320, height = portrait ? 320 : 240;
            const float focal = 245.0f;
            std::array<int, Kinds> seen{}, taken{};
            float firstArea = -1.0f, off = 0.0f;
            constexpr int kPictures = 26;
            for (int k = 0; k < kPictures; ++k)
            {
                // The hand: from one side to the other, looking at the carpet in front, then up to the wardrobe
                const float s = (float)k / (float)(kPictures - 1), time = 0.3f * (float)k;
                const glm::vec3 eye(-0.45f + 0.9f * s + 0.05f * std::sin(3.0f * time), 1.38f + 0.04f * std::sin(2.1f * time), 0.35f - 0.35f * s + 0.06f * std::sin(1.7f * time));
                const float pitch = glm::radians(-44.0f + 20.0f * s), yaw = glm::radians(14.0f * std::sin(1.3f * time));
                const glm::mat3 orientation = glm::mat3_cast(glm::angleAxis(yaw, glm::vec3(0.0f, 1.0f, 0.0f)) * glm::angleAxis(pitch, glm::vec3(1.0f, 0.0f, 0.0f)));
                std::vector<uint8_t> pixels((size_t)width * height);
                const glm::vec2 center(0.5f * (float)(width - 1), 0.5f * (float)(height - 1));
                std::array<int, Kinds> all{}, on{};
                for (int y = 0; y < height; ++y)
                    for (int x = 0; x < width; ++x)
                    {
                        const glm::vec3 d = orientation * glm::normalize(glm::vec3(((float)x - center.x) / focal, -((float)y - center.y) / focal, -1.0f));
                        float grey = 0.0f, distance = 0.0f;
                        const What what = room.Trace(eye, d, grey, distance);
                        pixels[(size_t)y * width + x] = (uint8_t)std::clamp(grey + 1.5f * normal(random), 0.0f, 255.0f);
                        if (k >= kPictures - 6 && d.y < -0.03f && finder.Get().HeightKnown && (x % 4) == 0 && (y % 4) == 0)
                        {
                            const glm::vec3 p = eye + d * ((finder.Get().Height - eye.y) / d.y);
                            if (glm::distance(p, eye) < 5.0f)
                            {
                                ++all[what];
                                on[what] += FloorFinder::Allows(finder.Get(), eye, p.x, p.z) ? 1 : 0;
                            }
                        }
                    }
                for (int w = 0; w < Kinds; ++w)
                {
                    seen[(size_t)w] += all[(size_t)w];
                    taken[(size_t)w] += on[(size_t)w];
                }
                // The device knows its own place to a few millimetres
                const glm::vec3 told = glm::vec3(eye.x * stretch, eye.y, eye.z * stretch) + 0.003f * glm::vec3(normal(random), normal(random), normal(random));
                const float points = k < 8 ? 0.16f : 0.0f;
                const glm::mat3 toldTurn = orientation * glm::mat3_cast(glm::quat(glm::radians(0.1f) * glm::vec3(normal(random), normal(random), normal(random))));
                if (finder.Wants(told, PictureRotation(toldTurn), (double)time))
                {
                    finder.Add(ShrinkPicture(pixels.data(), width, height, width, 1, glm::vec2(focal), center, told, toldTurn, (double)time), stretch != 1.0f ? &points : nullptr);
                    finder.Wait();
                    if (finder.Update().Area > 0.5f && firstArea < 0.0f)
                        firstArea = time;
                    if (k > 9 && finder.Get().HeightKnown)
                        off = std::max(off, std::abs(finder.Get().Height));
                }
            }
            const FloorFinder::Result& r = finder.Get();
            const auto part = [&](What w) { return seen[(size_t)w] ? 100.0f * (float)taken[(size_t)w] / (float)seen[(size_t)w] : 0.0f; };
            float outline = 0.0f;
            size_t holes = 0;
            for (const auto& loop : r.Outline)
            {
                float area = 0.0f;
                for (size_t i = 0, j = loop.size() - 1; i < loop.size(); j = i++)
                    area += 0.5f * (loop[j].x * loop[i].y - loop[i].x * loop[j].y);
                outline += area;
                holes += area < 0.0f ? 1 : 0;
            }
            // What the search shows of things that are no floor, more than a hand's breadth inside them (m2)
            float over = 0.0f;
            for (float z = -4.0f; z < 3.0f; z += FloorFinder::kCell)
                for (float x = -3.5f; x < 3.5f; x += FloorFinder::kCell)
                {
                    const bool wall = std::abs(x) > 2.5f || z < -3.12f || z > 2.6f, bed = x > 1.05f && z < -1.0f;
                    over += (wall || bed) && FloorFinder::Inside(r, x, z) ? FloorFinder::kCell * FloorFinder::kCell : 0.0f;
                }
            const bool good = r.HeightKnown && std::abs(r.Height) < 0.03f && (stretch == 1.0f || off < 0.03f) && firstArea >= 0.0f && firstArea < 3.1f && part(Carpet) > mostOf && part(Mirror) < 1.0f && part(Doors) < 14.0f && part(Bed) < 24.0f && over < 0.15f &&
                              std::abs(outline - r.Area) < 0.12f * r.Area + 0.1f;
            char line[400];
            std::snprintf(line, sizeof(line), "%s %s: height %+.3f m, half a m2 after %.1f s, area %.1f m2 (outline %.1f, %d pieces, %d holes, %.2f m2 of it wrong); taken: carpet %.0f %%, mirror %.1f %%, doors %.1f %%, bed %.1f %%, box %.1f %%\n",
                          good ? "ok" : "WRONG", name, r.Height, firstArea, r.Area, outline, (int)(r.Outline.size() - holes), (int)holes, over, part(Carpet), part(Mirror), part(Doors), part(Bed), part(Box));
            report += line;
            ok = ok && good;
        };
        run("patterned carpet", false, false, 90.0f, 1);
        run("patterned carpet, upright", false, true, 85.0f, 2);
        run("plain carpet", true, false, 80.0f, 3);
        run("movement measured too long", false, false, 90.0f, 6, 1.08f);
        return ok;
    }
}
