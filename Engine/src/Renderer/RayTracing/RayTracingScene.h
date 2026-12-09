#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

// The GPU ray tracing scene (shared by the Path Tracer and Ray Traced GI), a two-level BVH:
//  - BLAS: every mesh (primitive, custom mesh, model submesh, terrain, MultiMesh instance cluster) is arranged once in its own object space
//    into a binned SAH BVH (large meshes on a background thread); all objects using the same mesh share the same BLAS.
//  - TLAS: the instances (world matrix + BLAS + material) are rearranged on every change; moving objects only renew the TLAS.
// The materials (colour = colour setting x texture mean, metal / roughness, emission, Cutout / transparent coverage), this frame's lights (sun,
// point, spot, area; those given to Renderer3D) and the sky (the engine's ambient light setting) are bound to the compute shaders.
// CommonGLSL: structures, buffers (SSBO 0-7), trace / occluded, hit info (hitInfo), sky (ambient / background),
// a GGX BRDF and direct light with shadow rays (directLight).
namespace Conqueror
{
    class Scene;

    namespace RayTracingScene
    {
        struct Stats
        {
            int Triangles = 0;               // the total triangles of the instances (shared meshes counted in every instance)
            int Nodes = 0;                   // TLAS node (0: an empty scene)
            int Instances = 0;
            int UniqueMeshes = 0;            // the number of ready BLASes
            int PendingBuilds = 0;           // a BLAS being arranged in the background
            uint64_t GeometryVersion = 0;    // increases every time the scene's geometry / materials change
            glm::vec3 BoundsMin{ 0.0f }, BoundsMax{ 0.0f };
        };

        CQ_API const char* CommonGLSL();
        // 316: the hardware path tracing the rays ("Vulkan ray query"); nullptr: the software BVH (compute shader,
        // every GPU)
        CQ_API const char* GetHardwareBackend();
        // A compute program with "#version 450 core" + the local size + CommonGLSL + body (0: failed to compile, the
        // error in the log)
        CQ_API uint32_t CompileCompute(const std::string& name, const std::string& localSize, const std::string& body);
        // Updates the scene: the TLAS for the changed instances, the BLASes for new / changed meshes. wait: waits until the pending BLAS builds
        // finish (so the Path Tracer does not accumulate samples with missing geometry); false: a mesh that is not ready is ignored this frame (Ray Traced GI)
        // textures: the material colour textures are copied into an atlas (the Path Tracer samples them at the primary hit; Ray Traced GI uses the mean)
        CQ_API const Stats& Update(Scene& scene, bool wait = true, bool textures = false);
        CQ_API const Stats& GetStats();
        // Binds the scene + lights + sky to the program (SSBO 0-7; cubes bgUnit / lightUnit, texture averages
        // avgUnit); returns: a light / environment summary (change detection)
        CQ_API uint64_t Bind(uint32_t program, int bgUnit = 0, int lightUnit = 1, int avgUnit = 2);
        // 315: the number of colour textures the path tracer samples at the primary hit (filled tiles in the atlas; 0: not
        // supported / none)
        CQ_API int GetTextureLayerCount();
    }
}
