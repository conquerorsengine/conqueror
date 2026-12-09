#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

// Occlusion Culling (Unity): baked visibility. The view volume (the Occlusion Area, otherwise the area the static objects cover) is
// split into cells; which static objects can be seen from each cell is found on the GPU with ID images. In the game, the static objects
// not visible from the cell the camera is in are not drawn (their shadows stay). While an Occlusion Portal (door) is closed, what is
// behind it is hidden too.
namespace Conqueror
{
    class Scene;

    struct OcclusionAreaComponent
    {
        glm::vec3 Center{ 0.0f };
        glm::vec3 Size{ 10.0f, 5.0f, 10.0f };
        bool IsViewVolume = true;             // the camera can roam in this volume (the cells are here)
    };

    struct OcclusionPortalComponent
    {
        bool Open = true;                     // while closed what is behind it is hidden (Open = true when the door opens in the game)
        glm::vec3 Center{ 0.0f };
        glm::vec3 Size{ 1.0f, 2.0f, 0.2f };
    };

    struct OcclusionBakeSettings
    {
        float CellSize = 3.0f;                // m
        int Resolution = 64;                  // pixels per direction (6 directions)
        int SamplesPerCell = 5;               // 1: centre, 5: centre + 4 corners, 9: + the upper corners
    };

    struct OcclusionData
    {
        glm::vec3 Origin{ 0.0f };
        glm::vec3 CellSize{ 3.0f };
        glm::ivec3 Dims{ 0 };
        std::vector<uint64_t> Renderers;              // static objects (index -> UUID)
        std::vector<uint64_t> Portals;                // portal UUIDs (at most 32)
        std::vector<int32_t> CellIndex;               // cell -> index into Cells (-1: outside the view volume)
        struct Cell
        {
            std::vector<uint32_t> Visible;            // the visible object indices
            std::vector<uint32_t> PortalMask;         // for each: the portals that hide it when closed (bits)
        };
        std::vector<Cell> Cells;
        float BakeSeconds = 0.0f;

        CQ_API std::string Serialize() const;
        CQ_API static std::shared_ptr<OcclusionData> Deserialize(const std::string& data);
    };

    // The bake job: runs on the main thread (GL) split over frames, the editor does not freeze
    class CQ_API OcclusionBaker
    {
    public:
        OcclusionBaker();
        ~OcclusionBaker();
        bool Begin(Scene& scene, const OcclusionBakeSettings& settings, std::string& error);
        // Runs for budgetMs; true when done
        bool Step(float budgetMs);
        void Cancel();
        bool IsRunning() const;
        float Progress() const;
        std::shared_ptr<OcclusionData> Result() const;
    private:
        struct Impl;
        std::unique_ptr<Impl> m;
    };

    namespace OcclusionCulling
    {
        // The static objects not visible from the camera's cell (empty if there is no bake / the camera is outside
        // the cells)
        CQ_API void ComputeHidden(Scene& scene, const glm::vec3& cameraPosition, std::unordered_set<uint32_t>& hidden);
        // While selected / in the visualisation: the cells and portals
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity);
        CQ_API void DrawCells(Scene& scene, const glm::vec3& cameraPosition);
    }

    void RegisterOcclusionComponents();
}
