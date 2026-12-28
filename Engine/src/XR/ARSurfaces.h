#pragma once

#include "XR/ARCore.h"

#include <future>
#include <unordered_map>

// What the found surfaces of a room are: the floor, raised ones (a table, a bed, a seat), walls and the ceiling. ARKit gives a name to its
// planes, ARCore does not (every horizontal surface was "Horizontal", a bed as good as the floor). The lowest one facing up is the floor,
// unless the device has seen something lower beside it: the feature points of a carpet next to a bed say that the bed is not the floor before
// the carpet itself is found as a plane. A point or a plane that is only seen THROUGH a surface is its mirror image on a shiny floor
// and does not count. No device is needed here: the rules are the same for ARCore, ARKit and the tests.
namespace Conqueror::ARCore
{
    // What a ray from the screen meets: the surface something would stand on there
    struct SurfaceHit
    {
        glm::vec3 Point{ 0.0f };
        uint64_t PlaneId = 0;      // the found plane at this place and height, 0: only feature points say so, or the floor goes on there
        bool Floor = false;        // it is the floor of the room
        bool Local = false;        // something was found at this very place (not only the floor carried on)
        float Support = 0.0f;      // how much speaks for it
    };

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
        // The surface under a ray: at every height the ray passes, what the planes and the feature points near that place say. A device needs
        // several seconds for its first plane, and none comes on some floors: the points are there after the first step to the side.
        // reach: how far away the floor is carried on (m)
        bool Hit(const std::vector<Plane>& planes, const glm::vec3& origin, const glm::vec3& direction, float reach, SurfaceHit& out) const;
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
        static bool SeenThrough(const Point& point, const std::vector<Plane>& planes, float above);
        bool EstimateFromPoints(const std::vector<Plane>& planes, const glm::vec3& camera, float& height) const;
        void SetOutline(const std::vector<Plane>& planes, const Level& level);
        static std::vector<Plane> FindInPoints(const std::vector<Point>& all, const std::vector<Plane>& planes, const glm::vec3& camera);
        void TakeFound(std::vector<Plane> found);
        void AddFound(std::vector<Plane>& planes) const;

        std::unordered_map<int32_t, Point> m_Points;
        uint32_t m_Round = 0;
        Floor m_Floor;
        float m_Candidate = 0.0f, m_CandidateTime = 0.0f;   // a new height must stay for a moment
        uint64_t m_OutlineOf = 0;
        std::vector<Plane> m_Found;          // surfaces the feature points show
        std::future<std::vector<Plane>> m_Search;   // looked for beside the frames: with thousands of points it takes some milliseconds on a phone
        float m_FindTime = 0.0f;
        uint32_t m_FoundAt = 0;
        uint64_t m_NextFound = 1;
    };

    // The area of a plane's outline, square metres
    CQ_API float PlaneArea(const Plane& plane);
    // Is a point of the world (its x and z) inside the outline of a horizontal plane?
    CQ_API bool InsidePlane(const Plane& plane, float x, float z);
}
