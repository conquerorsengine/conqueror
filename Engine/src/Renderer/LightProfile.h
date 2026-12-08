#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <string>

// Light Profile (Unreal IES Texture): the light's intensity by angle. An .ies file or a Light Profile asset
// (.cqlightprofile). 8 samples (2 vec4) go to the shader: for a spot light axis -> outer cone angle, for a point light down
// -> up.
namespace Conqueror
{
    class Scene;

    struct LightProfileComponent
    {
        std::string Profile;     // .cqlightprofile ya da .ies
    };

    namespace LightProfiles
    {
        // maxAngleDegrees: the angle the samples span (0..maxAngle). false: the profile could not
        // be read
        CQ_API bool Sample(const std::string& path, float maxAngleDegrees, glm::vec4& out0, glm::vec4& out1);
        void RegisterComponents();
    }
}
