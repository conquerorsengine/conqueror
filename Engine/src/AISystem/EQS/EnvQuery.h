#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// Environment Query System (Unreal EQS): a generator produces candidate points / entities, tests filter or
// score each candidate (each test's raw values are normalised to 0..1 and summed with weights), the best ones
// are returned. Example: "a cover point that does not see the player, close to me, reachable by path".
namespace Conqueror
{
    class Scene;

    enum class EnvGeneratorType : int { Grid = 0, Ring, Entities };
    enum class EnvTestType : int { Distance = 0, Visibility, Dot, PathLength, Height };
    enum class EnvTestMode : int { Score = 0, Filter, FilterAndScore };

    // Context: the querier, an entity or a fixed point
    struct EnvContext
    {
        enum class Kind : int { Querier = 0, Entity, Point } Type = Kind::Querier;
        uint32_t EntityId = 0xFFFFFFFFu;
        glm::vec3 Point{ 0.0f };
    };

    struct EnvGenerator
    {
        EnvGeneratorType Type = EnvGeneratorType::Grid;
        EnvContext Center;                // grid / ring centre
        float Radius = 10.0f;             // grid half width / ring outer radius
        float Spacing = 2.0f;             // grid spacing
        int Rings = 3;
        int PointsPerRing = 12;
        std::string Tag;                  // Entities: oyun etiketi (GameTag) ya da gameplay tag
        bool ProjectToNavMesh = true;     // snap the points to the navigation mesh (to the ground with a ray if there is no mesh)
    };

    struct EnvTest
    {
        EnvTestType Type = EnvTestType::Distance;
        EnvTestMode Mode = EnvTestMode::Score;
        EnvContext Context;               // the context the distance / visibility / direction is measured against
        float FilterMin = -1e30f, FilterMax = 1e30f;   // raw value range (Filter)
        bool Visible = true;              // Visibility: are the visible ones wanted
        float Weight = 1.0f;              // < 0: a low value is preferred (e.g. near)
        float EyeHeight = 1.6f;           // visibility ray heights
        float ItemHeight = 0.6f;
    };

    struct EnvQueryItem
    {
        glm::vec3 Position{ 0.0f };
        uint32_t Entity = 0xFFFFFFFFu;
        float Score = 0.0f;
        bool Valid = true;
    };

    struct EnvQueryDesc
    {
        EnvGenerator Generator;
        std::vector<EnvTest> Tests;
        int MaxResults = 5;
    };

    namespace EnvQuery
    {
        // Run the query: results in descending score, only the valid ones (at most MaxResults); all of them into
        // 'all'
        CQ_API std::vector<EnvQueryItem> Run(Scene& scene, uint32_t querier, const EnvQueryDesc& desc, std::vector<EnvQueryItem>* all = nullptr);
        // .cqeqs (YAML) query file
        CQ_API bool Load(const std::string& path, EnvQueryDesc& out, std::string* error = nullptr);
        CQ_API bool Save(const std::string& path, const EnvQueryDesc& desc);
        // Debug drawing of the last query (green = good, red = filtered) for seconds seconds
        CQ_API void DebugDraw(const std::vector<EnvQueryItem>& items, float seconds);
    }
}
