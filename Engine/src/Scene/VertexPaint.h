#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Mesh Paint (Unreal "Vertex Color Painting"): per-object vertex colours. The data stays in the component
// (base64 RGBA8, saved with the scene), read on the GPU as a per-instance colour buffer from attribute 6;
// multiplied with the albedo in PBR materials, used by the "Vertex Color" node in Shader Graph. A painted
// object is drawn with LOD0.
namespace Conqueror
{
    class Scene;
    class Entity;
    class Mesh;

    struct VertexPaintRuntime;

    struct VertexPaintComponent
    {
        bool Enabled = true;
        std::string Data;                 // "vp1|n0,n1,...|base64(RGBA8 ...)" (the vertex count per mesh)

        // Runtime (not copied)
        std::shared_ptr<VertexPaintRuntime> Runtime;
        uint32_t Revision = 1;            // Increments when Data changes

        VertexPaintComponent() = default;
        VertexPaintComponent(const VertexPaintComponent& o) : Enabled(o.Enabled), Data(o.Data), Revision(o.Revision + 1) {}
        VertexPaintComponent& operator=(const VertexPaintComponent& o)
        {
            Enabled = o.Enabled;
            Data = o.Data;
            Runtime.reset();
            Revision = o.Revision + 1;
            return *this;
        }
    };

    namespace VertexPaint
    {
        // The entity's paintable meshes (the Model's static meshes or the Mesh Renderer's mesh)
        CQ_API std::vector<std::shared_ptr<Mesh>> MeshesOf(Entity entity);
        // Before drawing: prepare the GPU buffers; the buffer IDs in mesh order (no paint if empty)
        CQ_API const std::vector<uint32_t>* Prepare(Entity entity);
        // A sphere brush in world space: blend the vertices around the centre toward the colour (soft edge); the number of
        // vertices painted
        CQ_API int PaintSphere(Entity entity, const glm::vec3& worldCenter, float radius, const glm::vec4& color, float strength, float falloff = 0.5f,
                               uint32_t channelMask = 0xF);
        CQ_API void Fill(Entity entity, const glm::vec4& color);
        // Write all vertex colours of a mesh directly (procedural meshes: the inner faces of fracture
        // pieces)
        CQ_API void SetColors(Entity entity, int meshIndex, const std::vector<glm::vec4>& colors);
        CQ_API glm::vec4 GetColor(Entity entity, int meshIndex, int vertex);
        // Ray intersection with the object's real triangles (for the brush); the distance
        CQ_API bool Raycast(Entity entity, const glm::vec3& origin, const glm::vec3& direction, float& outDistance, glm::vec3& outNormal);
        // Release the runtime GPU resources (while the scene closes)
        CQ_API void ReleaseRuntime(VertexPaintComponent& component);
    }

    void RegisterVertexPaintComponents();
}
