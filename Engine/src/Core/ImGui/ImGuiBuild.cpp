// Unity build for ImGui. The GL functions through glad: on the Vulkan back end the glad pointers are
// bound to the GL -> Vulkan layer (VkGL)
#if defined(__APPLE__)
    #include <TargetConditionals.h>
#endif
#ifdef __ANDROID__
    // Android: ImGui's OpenGL ES 3 path (GLES3/gl3.h, libGLESv3). The engine's glad pointers are loaded from the same
    // driver too.
#elif defined(__EMSCRIPTEN__)
    // Web: ImGui's OpenGL ES 3 path, but the calls go through the glad pointers: to Emscripten's GL functions on WebGL 2, to the
    // GL -> WebGPU layer on the WebGPU back end (WebGPU has no WebGL context). The GLES header before glad: so the declarations
    // do not clash
    #define IMGUI_IMPL_OPENGL_ES3
    #include <GLES3/gl3.h>
    #include <glad/glad.h>
#elif defined(__APPLE__) && TARGET_OS_IPHONE
    // iOS / iPadOS: ImGui treats iOS as OpenGL ES 3 by itself; the calls go through the glad pointers to the GL -> Metal
    // layer (no OpenGL ES context, the OpenGLES framework is not linked). The GLES header before glad: so the declarations
    // do not clash
    #define IMGUI_IMPL_OPENGL_ES3
    #define GLES_SILENCE_DEPRECATION
    #include <OpenGLES/ES3/gl.h>
    #include <glad/glad.h>
#else
    #define IMGUI_IMPL_OPENGL_LOADER_CUSTOM
    #include <glad/glad.h>
#endif
// Systems without X11 headers (Android, HarmonyOS, Wayland-only AGL / Yocto images) (CMake gives the
// same definitions in GLFW_BUILD_X11=OFF / GLFW_BUILD_WAYLAND=OFF builds)
#if !defined(IMGUI_IMPL_GLFW_DISABLE_X11) && (defined(__ANDROID__) || defined(__OHOS__) || defined(__EMSCRIPTEN__) || (defined(__linux__) && !__has_include(<X11/Xatom.h>)))
    #define IMGUI_IMPL_GLFW_DISABLE_X11
#endif
#if !defined(IMGUI_IMPL_GLFW_DISABLE_WAYLAND) && (defined(__ANDROID__) || defined(__OHOS__) || defined(__EMSCRIPTEN__))
    #define IMGUI_IMPL_GLFW_DISABLE_WAYLAND
#endif
#include <backends/imgui_impl_opengl3.cpp>
#include <backends/imgui_impl_glfw.cpp>
