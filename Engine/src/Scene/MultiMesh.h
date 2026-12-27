#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

// MultiMesh (Godot MultiMeshInstance3D): thousands of copies of the same mesh (grass, trees, rocks, crowds)
// drawn with GPU instancing in a single draw call. The instances are scattered randomly in an area (optionally
// sitting on the terrain), laid out on a grid or placed one by one from a script. Shadows are a single
// instanced call too.
namespace Conqueror
{
    class Scene;
    class Mesh;
    class Material;
    class Texture2D;
    struct Model;

    enum class MultiMeshSource : int { Primitive = 0, Model };
    enum class MultiMeshMode : int { Scatter = 0, Grid, Manual };

    struct MultiMeshComponent
    {
        MultiMeshSource Source = MultiMeshSource::Primitive;
        int Primitive = 0;                    // 0 cube, 1 sphere, 2 plane, 3 cylinder
        std::string ModelPath;
        glm::vec4 Color{ 1.0f };
        float Metallic = 0.0f;
        float Roughness = 0.6f;
        std::string Texture;                  // an optional albedo texture on a primitive source

        MultiMeshMode Mode = MultiMeshMode::Scatter;
        int Count = 200;
        glm::vec3 Area{ 20.0f, 0.0f, 20.0f }; // a local box (centred)
        int Seed = 1;
        glm::vec2 ScaleRange{ 0.8f, 1.2f };
        bool RandomYaw = true;
        float ColorVariation = 0.15f;         // per-instance brightness / hue variation
        bool SnapToTerrain = false;           // sit on the terrain surface in the scene
        glm::vec3 GridCount{ 10.0f, 1.0f, 10.0f };
        glm::vec3 Spacing{ 2.0f };
        std::string InstanceData;             // Manual: "x y z yaw scale r g b a;..." (script / save)

        bool CastShadows = true;
        bool ReceiveShadows = true;
        float CullDistance = 0.0f;            // the cluster is not drawn if the camera is beyond this distance (0 = off)

        // Runtime (local space)
        std::vector<glm::mat4> Transforms;
        std::vector<glm::vec4> Colors;
        uint64_t Signature = 0;               // the signature of the generation parameters (Scatter / Grid)
        uint64_t Version = 0;                 // the instance data version (the GPU upload is matched with it)
        bool ManualDirty = false;             // a script changed it: InstanceData will be rewritten
        glm::vec3 BoundsMin{ 0.0f }, BoundsMax{ 0.0f };
        std::shared_ptr<Material> RuntimeMaterial;
        std::shared_ptr<Texture2D> RuntimeTexture;
        std::string LoadedTexture;
        std::shared_ptr<Model> RuntimeModel;
        std::string LoadedModel;
        int Instances = 0;                    // info
        int DrawCalls = 0;                    // info: the draw calls in the last frame
    };

    namespace MultiMesh
    {
        // Regenerate the instances if needed, update the GPU buffers (in the editor and in the
        // game)
        CQ_API void Update(Scene& scene);
        // Draw the visible clusters (Scene::RenderScene3D)
        CQ_API void Render(Scene& scene);
        // Shadow pass: for every instance range inside the planes (the cascade's light volume; nullptr =
        // all) (mesh, world matrix, instance buffer, first instance, instance count, two-sided, the number of this state
        // of the instances: no other one has it)
        CQ_API void ForEachShadowBatch(Scene& scene, const glm::vec4* planes,
                                       const std::function<void(const Mesh&, const glm::mat4&, uint32_t, uint32_t, uint32_t, bool, uint64_t)>& fn);

        // Script / editor helpers (switch to Manual mode)
        CQ_API int AddInstance(MultiMeshComponent& c, const glm::mat4& local, const glm::vec4& color = glm::vec4(1.0f));
        CQ_API bool SetInstance(MultiMeshComponent& c, int index, const glm::mat4& local);
        CQ_API bool SetInstanceColor(MultiMeshComponent& c, int index, const glm::vec4& color);
        CQ_API void SetCount(MultiMeshComponent& c, int count);
        CQ_API void Clear(MultiMeshComponent& c);
        CQ_API void MarkChanged(MultiMeshComponent& c);

        CQ_API void ForgetScene(Scene* scene);
        CQ_API void ClearCache();               // GPU buffers (before the Renderer shuts down)
    }

    void RegisterMultiMeshComponents();
}
