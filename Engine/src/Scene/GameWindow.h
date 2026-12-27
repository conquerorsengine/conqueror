#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

// Window (the Godot Window node; in Unity multi-display Display.Activate only goes fullscreen on a second monitor): a separate
// operating system window in the game. The camera in Camera draws into this window (a Render Target is added to the camera, the
// texture is shown in the window); the window is moved and resized, its close button emits the close_requested signal and
// OnCloseRequested is called in scripts. OpenGL: the window has a context that shares the main window's textures; Vulkan, Direct3D, Metal
// and WebGPU: the back end shows the camera's texture in it (GraphicsContext::ShowInWindow). A real window opens on Play in the editor too
// and closes when the game stops. Phones and the web have a single window: the component does nothing there.
namespace Conqueror
{
    class Scene;

    struct GameWindowComponent
    {
        std::string Title = "Window";
        glm::vec2 Size{ 640.0f, 360.0f };
        glm::vec2 Position{ 120.0f, 120.0f };   // screen coordinate (if the system allows; Wayland picks the window position itself)
        bool Visible = true;
        bool Borderless = false;
        bool AlwaysOnTop = false;
        bool Resizable = true;
        bool HideOnClose = true;                // the close button hides the window (if off, only the signal / OnCloseRequested)
        uint64_t Camera = 0;                    // the camera drawing into this window (only for this window; it must not be the main camera)

        // Runtime
        void* Handle = nullptr;                 // GLFWwindow
        bool Failed = false;                    // the system opens no further window: said once, not tried again in every frame
        bool Open = false;
        bool Focused = false;
        int Frames = 0;                         // the number of frames shown
        bool ProbeRequest = false;              // test: the brightness of the centre region is measured on the next present
        float ProbeMean = -1.0f, ProbeTop = -1.0f, ProbeBottom = -1.0f, ProbeBlue = -1000.0f;
        glm::vec2 AppliedSize{ 0.0f }, AppliedPosition{ -1e9f };
        std::string AppliedTitle;
        bool AppliedVisible = false, AppliedTop = false;
        uint32_t VertexArray = 0;               // OpenGL: the window context's VAO (VAOs are not shared between contexts)
    };

    namespace GameWindows
    {
        // Every frame in the game: open / update / present the windows
        CQ_API void Update(Scene& scene);
        // When the game stops: this scene's windows close
        CQ_API void ForgetScene(Scene* scene);
        CQ_API bool Show(Scene& scene, uint32_t entity, bool visible);
        CQ_API bool GrabFocus(Scene& scene, uint32_t entity);
        // GPU resources (before the OpenGL context closes; the static shader was deleted without a context at exit
        // and crashed)
        CQ_API void Shutdown();
    }

    void RegisterGameWindowComponents();
}
