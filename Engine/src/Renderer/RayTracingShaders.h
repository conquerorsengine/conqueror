#pragma once

#include "Core/Base/Base.h"

#include <string>

namespace Conqueror
{
    class Scene;

    // Ray Tracing Shader (Unity RayTracingShader): a shader sending rays at the scene's triangles. Since OpenGL has no hardware
    // ray tracing pipeline, it runs on a compute shader: a BVH (bounding volume hierarchy) is built from the Mesh Renderers in the
    // scene and uploaded to the GPU. The file (.cqraytrace) writes only this function:
    //     vec4 RayGeneration(ivec2 pixel, vec2 uv)
    // Ready: bool CQ_TraceRay(vec3 origin, vec3 direction, float maxDistance, out CQ_RayHit hit),
    //        CQ_CameraRay(uv, out origin, out direction), u_SunDirection, u_SunColor, u_Time.
    // From a script: RayTracingDispatch("Assets/Shadows.cqraytrace", "Assets/Result.cqrt") -> the result is written to the render texture.
    namespace RayTracingShaders
    {
        constexpr const char* Extension = ".cqraytrace";
        // From the active scene's primary camera; the target is a .cqrt render texture. False on failure
        // (GetError)
        CQ_API bool Dispatch(Scene& scene, const std::string& shader, const std::string& targetTexture);
        CQ_API std::string GetError(const std::string& shader);
        // Info about the last built acceleration structure (BVH)
        CQ_API int GetTriangleCount();
        CQ_API int GetNodeCount();
        CQ_API void Shutdown();
    }
}
