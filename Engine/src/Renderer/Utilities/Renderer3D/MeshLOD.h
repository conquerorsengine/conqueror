#pragma once

#include "Core/Base/Base.h"
#include "Mesh.h"

#include <array>
#include <cstdint>
#include <memory>

// Automatic LOD generation (Unreal "LOD Settings / Reduction Settings"): with MeshSimplifier each level is
// generated with the Reduction share of the previous one's triangles and attached to the mesh; the renderer
// chooses by screen size. Large meshes are simplified on a background thread, the GPU buffers are built on the
// main thread (Update).
namespace Conqueror::MeshLOD
{
    struct Settings
    {
        int Levels = 3;                                   // number of extra levels (1..4)
        float Reduction = 0.5f;                           // share of triangles kept per level
        std::array<float, 4> ScreenSizes{ 0.35f, 0.15f, 0.06f, 0.025f };   // the threshold for switching to level i+1
    };

    CQ_API uint64_t Signature(const Settings& settings);
    // Synchronous generation (tools / scripts); the number of extra levels generated
    CQ_API int Generate(const std::shared_ptr<Mesh>& mesh, const Settings& settings);
    // Generate in the background (no new job for a mesh that already has a pending one); true: the job is
    // queued or already done
    CQ_API bool RequestAsync(const std::shared_ptr<Mesh>& mesh, const Settings& settings);
    CQ_API bool IsPending(const Mesh* mesh);
    // Build the GPU meshes of finished jobs (every frame on the main thread)
    CQ_API void Update();
    CQ_API void Clear(const std::shared_ptr<Mesh>& mesh);
}
