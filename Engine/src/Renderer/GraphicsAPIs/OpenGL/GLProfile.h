#pragma once

#include "Core/Base/Base.h"

#include <string>

// OpenGL profile selection and compatibility layer. The engine is written against the OpenGL 4.5 (DSA) API; in older desktop
// contexts (3.3 / 4.1 core, macOS) and in OpenGL ES 3.x (Android, AGL, the basis of WebGL2) the missing functions
// are filled in with bind-to-edit emulations, and the shaders are translated to the target GLSL version.
//   Selection: --gl=4.6 | 4.5 | 4.1 | 3.3 | es | es3.2 | es3.1 | es3.0 | webgl2   or the CQ_GL_PROFILE environment variable
namespace Conqueror::GLProfile
{
    enum class Kind : int { Auto = 0, GL46, GL45, GL41, GL33, GLES32, GLES31, GLES30 };

    struct Info
    {
        bool ES = false;
        int Major = 4, Minor = 6;
        bool HasDSA = true;                 // 4.5+ desktop
        int GLSLVersion = 450;              // shader target
        bool GLSLES = false;
        bool UniformBindingLayouts = true;  // layout(binding=N) can be written (420+, ES 3.1+, or 420pack)
        bool Use420Pack = false;            // with GL_ARB_shading_language_420pack on 3.3 / 4.1
        bool UniformInitializers = true;    // no uniform initial values in ES
        bool MultisampleTextures = true;    // not in ES 3.0
        bool PolygonMode = true;            // no wireframe in ES
        bool TimerQueries = true;
        bool TextureBarrier = true;         // a texture may be read while it is bound as a target (4.5, GL_NV_texture_barrier); never in ES
        bool ClipControl = false;           // clip space from 0 to 1 (4.5, GL_EXT_clip_control in ES): the reversed scene depth (Renderer/SceneDepth.h)
        // GL_EXT_multisampled_render_to_texture (phones): the samples stay in the tile memory, only the finished pixels are written to the texture
        bool TileResolve = false;
        std::string Description;            // "OpenGL ES 3.2 (Mesa ...)"
    };

    // Info::TileResolve: attaches the texture to the bound framebuffer to be drawn with this many samples / makes the matching depth renderbuffer
    CQ_API void FramebufferTexture2DMultisample(unsigned int target, unsigned int attachment, unsigned int texture, int samples);
    CQ_API void TileRenderbufferStorage(int samples, unsigned int format, int width, int height);

    CQ_API void SetRequested(Kind kind);
    CQ_API Kind GetRequested();
    // "4.1", "es3.2", "webgl2" ...
    CQ_API bool Parse(const std::string& text, Kind& out);
    CQ_API const char* KindName(Kind kind);
    // Command line (--gl=X / --gl X) > CQ_GL_PROFILE > Auto
    CQ_API Kind Resolve(int argc, char** argv);

    // GLFW hints before the window is created (after glfwDefaultWindowHints)
    CQ_API void ApplyWindowHints();
    // After the context is current + glad is loaded: detect the version, load / emulate the missing
    // functions
    CQ_API void OnContextCreated(void* (*getProc)(const char* name));
    CQ_API const Info& Current();
    // Do the engine's desktop shaders compiled without translation ("#version 450 core": compute paths, virtual geometry, GPU particles,
    // ray tracing, occlusion baking) run in this profile: desktop GL 4.3+. On ES / WebGL 2 / 3.3 / 4.1 / WebGPU these paths are off and the engine
    // switches to the fallback path (on a 4.6 driver --gl=3.3 / es3.2 behave like the real card too)
    CQ_API bool RawComputeShaders();
    // The "#version ..." string for the ImGui OpenGL3 back end
    CQ_API const char* ImGuiGLSLVersion();
    // How many draw buffer lists set so far had an empty (GL_NONE) slot below a bound one (some drivers lose the outputs after it; the
    // engine's lists have none)
    CQ_API unsigned int DrawBufferGapCount();
}
