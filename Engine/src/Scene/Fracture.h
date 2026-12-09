#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <vector>

// Chaos Destruction / Geometry Collection (simple): the object's mesh is split into Voronoi cells (convex
// polyhedron clipping; the inner faces in a separate colour), and with enough collision impulse or a script
// request the object breaks into pieces. The pieces become physics bodies with their own convex colliders and
// masses by their volumes, flung outward.
namespace Conqueror
{
    class Scene;
    class Mesh;

    namespace Physics3D { struct ContactEvent; }

    struct FractureComponent
    {
        int Pieces = 12;                  // number of Voronoi cells (2..64)
        int Seed = 7;
        float BreakImpulse = 6.0f;        // collision impulse threshold (0 = only script / FractureBreak)
        float ExplosionSpeed = 1.5f;      // the speed at which the pieces fly away from the break point (m/s)
        float PieceLifetime = 10.0f;      // s (0 = persistent)
        glm::vec3 InteriorColor{ 0.72f, 0.66f, 0.58f };
        bool InheritVelocity = true;

        // Runtime
        bool Broken = false;
        int PieceCount = 0;
    };

    namespace Fracture
    {
        struct Piece
        {
            std::shared_ptr<Mesh> PieceMesh;
            std::vector<glm::vec4> Colors;   // vertex colours (inner faces InteriorColor)
            glm::vec3 Center{ 0.0f };
            float Volume = 0.0f;
        };

        // The pieces in local space (from the cache for the same mesh / count / seed)
        CQ_API const std::vector<Piece>& BuildPieces(const std::shared_ptr<Mesh>& source, int count, uint32_t seed, const glm::vec3& interiorColor);
        // Break the object: piece entities are created, the source is deleted; the piece count
        CQ_API int Break(Scene& scene, uint32_t entity, const glm::vec3& worldPoint, float impulse);
        // Collision notification (a break is queued if the threshold is exceeded)
        CQ_API void OnContact(Scene& scene, const Physics3D::ContactEvent& event);
        // Queued breaks + piece lifetimes
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void ForgetScene(Scene* scene);
        // The piece meshes hold GPU resources: they must be released before the GL context closes
        CQ_API void ClearCache();
    }

    void RegisterFractureComponents();
}
