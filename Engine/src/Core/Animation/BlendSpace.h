#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

namespace Conqueror
{
    // Blend Space (Unreal Blend Space / Blend Space 1D): axes and clips placed on the axes (.cqblendspace). An Animator state
    // uses this file in its "Blend Space" field: the state's blend parameters drive the axes, the clips blend with the weights
    // of the nearest samples (1D linear, 2D freeform Cartesian).
    struct BlendSpaceAxis
    {
        std::string Name = "Speed";
        float Min = 0.0f;
        float Max = 1.0f;
        int Divisions = 4;   // grid in the editor
    };

    struct BlendSpaceSample
    {
        std::string Clip;    // clip name in the model
        glm::vec2 Position{ 0.0f };
    };

    struct BlendSpaceAsset
    {
        bool Is2D = true;
        BlendSpaceAxis AxisX, AxisY;
        std::string ClipsFrom;   // model for the clip list (editor)
        std::vector<BlendSpaceSample> Samples;
    };

    namespace BlendSpaces
    {
        CQ_API bool Load(const std::string& path, BlendSpaceAsset& out, std::string* error = nullptr);
        CQ_API std::string ToText(const BlendSpaceAsset& asset);
        CQ_API bool Save(const std::string& path, const BlendSpaceAsset& asset);
        CQ_API BlendSpaceAsset Default(bool is2D);
    }
}
