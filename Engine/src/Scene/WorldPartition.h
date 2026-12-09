#pragma once

#include "Core/Base/Base.h"

#include <cstdint>

// World Partition (Unreal): the world is split into grid cells; in the game the cells within the loading range of the streaming
// sources (Streaming Source, otherwise the main camera) are loaded and the far ones unloaded (not drawn, no physics / scripts).
// Large open worlds stay in a single scene.
namespace Conqueror
{
    class Scene;

    struct WorldPartitionComponent
    {
        bool EnableStreaming = true;
        float CellSize = 64.0f;               // m
        float LoadingRange = 128.0f;          // m (from the streaming source to the cell edge)
        float UpdateInterval = 0.25f;         // s
        // Bilgi
        int Cells = 0;
        int LoadedCells = 0;
        int StreamedActors = 0;
    };

    struct WorldPartitionStreamingSourceComponent
    {
        bool Enabled = true;
    };

    // An always-loaded object outside spatial loading (Unreal "Is Spatially Loaded" off)
    struct AlwaysLoadedComponent
    {
        bool Enabled = true;                  // (an empty component becomes a tag in entt; a field is needed)
    };

    namespace WorldPartition
    {
        CQ_API void BeginPlay(Scene& scene);
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void Forget(Scene& scene);
        CQ_API void DrawGizmo(Scene& scene, uint32_t entity);
    }

    void RegisterWorldPartitionComponents();
}
