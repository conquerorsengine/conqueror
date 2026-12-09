#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>

// CSG (Godot CSGShape3D): box / sphere / cylinder / cone shapes are combined in the hierarchy with union,
// subtraction and intersection into a single mesh (BSP tree). The root CSG object draws the result with a Mesh
// Renderer and optionally gets a static Mesh Collider; child CSG objects only provide geometry. Rebuilt on a
// change (transform / settings).
namespace Conqueror
{
    class Scene;
    class Mesh;

    enum class CSGShapeType : int { Box = 0, Sphere, Cylinder, Cone };
    enum class CSGOperation : int { Union = 0, Subtraction, Intersection };

    struct CSGShapeComponent
    {
        CSGShapeType Shape = CSGShapeType::Box;
        CSGOperation Operation = CSGOperation::Union;    // how it applies to the parent CSG (ignored on the root)
        glm::vec3 Size{ 2.0f };           // kutu
        float Radius = 1.0f;              // sphere / cylinder / cone
        float Height = 2.0f;
        int Sides = 24;                   // sphere / cylinder segment count
        bool SmoothFaces = false;         // sphere / cylinder smooth normals
        bool UseCollision = true;         // static collider on the root

        // Runtime
        uint64_t BuiltSignature = 0;
        int Triangles = 0;
    };

    namespace CSG
    {
        // Rebuild the meshes of the root CSG objects if needed (in the editor and in the game)
        CQ_API void Update(Scene& scene);
        // Build a root at once; the triangle count
        CQ_API int Rebuild(Scene& scene, uint32_t root);
    }

    void RegisterCSGComponents();
}
