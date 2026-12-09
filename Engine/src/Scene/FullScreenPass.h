#pragma once

#include "Core/Base/Base.h"

#include <string>

namespace Conqueror
{
    // Full Screen Pass (Unity URP Full Screen Pass / Image Effect Shader, HDRP Custom Pass): applies a full-screen shader you write
    // (Create > Shader > Image Effect Shader) to the scene image. Added to an object in the scene like a volume; the enabled ones
    // run in Order.
    //
    // The shader file (.glsl) writes only this function:  vec4 Effect(vec2 uv)
    // Ready variables: sampler2D u_Source (HDR scene colour), sampler2D u_Depth, u_Time, u_Resolution, u_Intensity
    enum class FullScreenPassInjection : int { BeforePostProcess = 0, AfterPostProcess };

    struct FullScreenPassComponent
    {
        std::string Shader;            // a project-relative .glsl
        float Intensity = 1.0f;        // 0 = no effect, 1 = full (blend with the source)
        int Order = 0;
        FullScreenPassInjection Injection = FullScreenPassInjection::BeforePostProcess;
    };

    void RegisterFullScreenPassComponents();
}
