#pragma once

#include "XR/ARCore.h"

#include <unordered_map>

// What the found surfaces of a room are: the floor, raised ones (a table, a bed, a seat), walls and the ceiling. ARKit gives a name to its
// planes, ARCore does not (every horizontal surface was "Horizontal", a bed as good as the floor). The lowest one facing up is the floor,
// unless the device has seen something lower beside it: the feature points of a carpet next to a bed say that the bed is not the floor before
// the carpet itself is found as a plane. A point or a plane that is only seen THROUGH a surface is its mirror image on a shiny floor
// and does not count. No device is needed here: the rules are the same for ARCore, ARKit and the tests.
namespace Conqueror::ARCore
{
    class CQ_API SurfaceMap
    {
    public:
        void Reset();
        // Feature points in world space (x, y, z, confidence 0..1) with their numbers: a point seen again replaces its old place
        void AddPoints(const float* xyzc, const int32_t* ids, int count, const glm::vec3& camera);
        // Names the planes (Plane::Label) and finds the floor. seconds: the time since the last call
        void Update(std::vector<Plane>& planes, const glm::vec3& camera, float seconds);

        // The floor stays known while its planes are lost for a while
        const Floor& GetFloor() const { return m_Floor; }
        int PointCount() const { return (int)m_Points.size(); }

    private:
        struct Point
        {
            glm::vec3 Position{ 0.0f };
            glm::vec3 Camera{ 0.0f };   // where it was seen from
            float Confidence = 0.0f;
            uint32_t Seen = 0;
        };
        struct Level   // planes at about the same height
        {
            float Height = 0.0f, Area = 0.0f;
            std::vector<size_t> Planes;
        };
        bool SeenThrough(const Point& point, const std::vector<Plane>& planes, float above) const;
        bool EstimateFromPoints(const std::vector<Plane>& planes, const glm::vec3& camera, float& height) const;
        void SetOutline(const std::vector<Plane>& planes, const Level& level);

        std::unordered_map<int32_t, Point> m_Points;
        uint32_t m_Round = 0;
        Floor m_Floor;
        float m_Candidate = 0.0f, m_CandidateTime = 0.0f;   // a new height must stay for a moment
        uint64_t m_OutlineOf = 0;
    };

    // The area of a plane's outline, square metres
    CQ_API float PlaneArea(const Plane& plane);
    // Is a point of the world (its x and z) inside the outline of a horizontal plane?
    CQ_API bool InsidePlane(const Plane& plane, float x, float z);
}
