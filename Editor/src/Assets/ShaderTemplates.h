#pragma once

#include <string>

// Create > Shader templates
namespace Conqueror::Editor::ShaderTemplates
{
    std::string Lit();                  // .cqsh: built-in PBR + a user surface function (Unity Standard Surface Shader)
    std::string Unlit();                // .cqsh: unlit
    std::string UI();                   // .cqsh: UI Image / Raw Image > Material (Position As UV1 -> v_UV1)
    std::string ImageEffect();          // .glsl: Full Screen Pass (Unity Image Effect Shader)
    std::string CustomRenderTexture();  // .glsl: Custom Render Texture update
    std::string Compute();              // .comp: GPU compute (ComputeDispatch from a script)
    std::string RayTracing();           // .cqraytrace: rays into the scene (RayTracingDispatch from a script)
}
