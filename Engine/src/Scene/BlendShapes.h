#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>
#include <vector>

// Blend shapes (Unity Skinned Mesh Renderer BlendShapes, Unreal Morph Targets, Godot Blend Shapes): the morph targets in the
// model are blended with their weights. The active weight = the animation (the morph curves in the clip, including the state
// machine / blending / layers) + the weight in this component (Inspector sliders, the script's SetBlendShapeWeight). The deltas
// are summed on the CPU only when the weights change and added in the vertex stage (the colour, shadow and motion vector passes
// see the same shape).
namespace Conqueror
{
    class Scene;
    struct Model;
    namespace Scripting { class NativeRegistry; }

    struct BlendShapeWeight
    {
        std::string Name;
        float Weight = 0.0f;
    };

    struct BlendShapesComponent
    {
        std::vector<BlendShapeWeight> Weights;   // weights given by hand (by name)
        // Bilgi
        int Count = 0;                           // the number of blend shapes in the model
        int Active = 0;                          // the number of non-zero active weights in the last frame
    };

    namespace BlendShapes
    {
        // Every frame before drawing: active weights -> delta textures (unchanged ones are not
        // recomputed)
        CQ_API void Update(Scene& scene);
        // The delta textures for the entity's animated meshes (in mesh order, 0: no morph); nullptr
        // if none
        CQ_API const std::vector<uint32_t>* GetTextures(const Scene& scene, uint32_t entity);
        CQ_API void Forget(const Scene& scene);
        // The model's blend shape names (Skeleton::MorphNames)
        CQ_API const std::vector<std::string>* Names(Scene& scene, uint32_t entity);
        CQ_API bool SetWeight(Scene& scene, uint32_t entity, const std::string& name, float weight);
        CQ_API float GetWeight(Scene& scene, uint32_t entity, const std::string& name);
        void RegisterNatives(Scripting::NativeRegistry* vm);
    }

    void RegisterBlendShapeComponents();
}
