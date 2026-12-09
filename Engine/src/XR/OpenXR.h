#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <string>

// OpenXR (Unity XR Plug-in Management > OpenXR, Unreal's OpenXR plug-in, Godot OpenXR): a real headset. The loader is opened at
// run time (libopenxr_loader.so.1 / openxr_loader.dll); the active runtime (Monado, SteamVR, Meta Quest Link, WMR ...) provides
// the headset. The OpenGL context is bound to the session (Wayland: EGL / XR_MNDX_egl_enable, X11: GLX / XR_KHR_opengl_enable,
// Windows: WGL), one swapchain per eye; the scene is drawn in HDR for each eye with its own pose and field of view, tone-mapped
// and sent to the headset. The head and hand poses + buttons drive the XR Origin / XR Controller (without a headset the XR Device
// Simulator runs).
namespace Conqueror
{
    class Scene;

    namespace OpenXR
    {
        struct HandInput
        {
            bool Active = false;            // the controller is tracked
            float Trigger = 0.0f, Grip = 0.0f;
            bool Primary = false, Secondary = false, Menu = false, StickClick = false;
            glm::vec2 Stick{ 0.0f };
        };

        struct Status
        {
            bool LoaderFound = false;
            bool InstanceCreated = false;
            bool SessionCreated = false;
            bool Running = false;           // the session is running (frames go to the headset)
            int SessionState = 0;           // XrSessionState
            std::string Runtime;            // the runtime's name and version
            std::string System;             // the headset's name
            std::string Binding;            // EGL / GLX / WGL
            uint32_t EyeWidth = 0, EyeHeight = 0;
            uint64_t FramesSubmitted = 0;   // frames with a successful xrEndFrame and layers
            std::string Error;
        };

        // Open a session with the active OpenGL context (when the game starts). false if there is no
        // runtime: the simulator stays
        CQ_API bool Start();
        CQ_API void Stop();
        CQ_API bool IsRunning();
        CQ_API const Status& GetStatus();
        // Every game frame: events, actions, frame wait, drawing and submitting both eyes (the GL state is
        // restored)
        CQ_API void RenderFrame(Scene& scene);
        // In tracking space (Stage: floor origin, metres)
        CQ_API bool HeadPose(glm::vec3& position, glm::quat& rotation);
        CQ_API bool HandPose(int hand, glm::vec3& position, glm::quat& rotation);   // 0 left, 1 right (aim pose)
        CQ_API HandInput Hand(int hand);
        CQ_API void Haptic(int hand, float amplitude, float seconds);
        // Should it open when the game starts, by the project setting or CQ_OPENXR=1
        CQ_API bool WantedAtStartup();
        // Test: the mean linear colour of an eye's last drawn HDR image
        CQ_API bool ProbeEyeMean(int eye, glm::vec3& mean);
    }
}
