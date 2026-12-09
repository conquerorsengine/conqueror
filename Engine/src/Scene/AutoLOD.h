#pragma once

#include "Core/Base/Base.h"

#include <cstdint>

// Auto LOD (Unreal Static Mesh "LOD Settings"): a simplified LOD chain is generated for the meshes of the
// model the component is on (QEM). The LODs belong to the mesh asset: all objects using the same model share
// them.
namespace Conqueror
{
    class Scene;

    struct AutoLODComponent
    {
        int Levels = 3;                  // extra levels (1..4)
        float Reduction = 0.5f;          // share of triangles kept per level
        float ScreenSize1 = 0.35f;       // LOD1 when the screen size (radius / distance * projection) goes below this
        float ScreenSize2 = 0.15f;
        float ScreenSize3 = 0.06f;
        float ScreenSize4 = 0.025f;

        // Info (runtime)
        int Triangles0 = 0, Triangles1 = 0, Triangles2 = 0, Triangles3 = 0, Triangles4 = 0;
        int CurrentLOD = 0;
        bool Pending = false;
    };

    namespace AutoLOD
    {
        // Finish pending generation, start the LODs the components want, update the info fields
        CQ_API void Update(Scene& scene);
        // Synchronous generation (script / tool): the number of levels generated
        CQ_API int GenerateNow(Scene& scene, uint32_t entity);
    }

    void RegisterAutoLODComponents();
}
