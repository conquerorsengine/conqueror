#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

// 2D skeleton (Godot Skeleton2D / Bone2D + IK modifications, Unity 2D Animation IK): the bones are an ordinary
// entity hierarchy (sprites under the bone), Bone 2D defines the bone along local +X with the Length and draws a
// bone gizmo in the editor. IK 2D is added to the tip bone; it extends the chain (CCD or two-bone analytic) to the
// target.
namespace Conqueror
{
    class Scene;

    struct Bone2DComponent
    {
        float Length = 1.0f;                  // along local +X (multiplied by the world scale)
        bool ShowGizmo = true;
        glm::vec4 GizmoColor{ 0.95f, 0.75f, 0.3f, 0.9f };
    };

    enum class IK2DSolver : int { CCD = 0, TwoBone };

    struct IK2DComponent
    {
        bool Enabled = true;
        IK2DSolver Solver = IK2DSolver::CCD;
        uint64_t Target = 0;
        int ChainLength = 2;                  // number of joints rotated (CCD)
        int Iterations = 10;
        bool FlipBend = false;                // two bones: which side the elbow / knee bends to
        float Weight = 1.0f;
        bool RunInEditor = true;

        // Runtime
        float Error = 0.0f;                   // between the tip and the target (info)
    };

    namespace Skeleton2D
    {
        CQ_API void Update(Scene& scene, bool runtime);
        CQ_API void DrawEditorGizmos(Scene& scene, const std::vector<uint32_t>& selection);
    }

    void RegisterSkeleton2DComponents();
}
