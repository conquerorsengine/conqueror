#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <string>
#include <vector>

// ARCore (Unity AR Foundation + the Google ARCore XR Plugin, Unreal Google ARCore, the Godot ARCore plug-in): real AR on Android phones
// and tablets. Google's ARCore SDK (libarcore_sdk_c.so, "ARCore Additional Terms of Service") is not in the repository: the APK packager
// downloads it from Google Maven for AR projects, and the engine opens it with dlopen at run time. The camera image becomes the scene's
// background, the AR camera takes the device's pose and field of view, planes and hit testing are open to scripts. On iPhone / iPad the
// same functions work with Apple ARKit (XR/ARKitBridge.h, Platform/iOS/ARKitSession.mm). Not on the desktop: the AR template uses its own
// simulation (AR Simulation) there.
namespace Conqueror
{
    namespace ARCore
    {
        struct Plane
        {
            uint64_t Id = 0;
            glm::vec3 Position{ 0.0f };          // centre (ARCore world space, metres)
            glm::quat Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };   // local +Y = the plane normal
            float ExtentX = 0.0f, ExtentZ = 0.0f;
            int Type = 0;                         // 0 horizontal facing up (floor, table), 1 horizontal facing down (ceiling), 2 vertical (wall)
            std::vector<glm::vec2> Polygon;       // local XZ boundary
        };

        struct HitResult
        {
            glm::vec3 Point{ 0.0f };
            glm::vec3 Normal{ 0.0f, 1.0f, 0.0f };
            uint64_t PlaneId = 0;
            float Distance = 0.0f;
        };

        // Project setting (XR Plug-in Management > ARCore) and Android
        CQ_API bool WantedAtStartup();
        CQ_API bool Start();
        CQ_API void Stop();
        // Every frame, before the scripts (in the GL context): frame update, camera image, pose, planes
        CQ_API void Update();
        CQ_API bool IsRunning();
        // "Unavailable", "Installing", "Waiting for camera permission", "Initializing", "Tracking", "Limited"
        CQ_API const std::string& GetTrackingState();
        CQ_API const std::string& GetError();
        CQ_API bool CameraPose(glm::vec3& position, glm::quat& rotation);
        CQ_API float CameraFovY();               // degrees (the physical camera's vertical field of view)
        CQ_API const std::vector<Plane>& GetPlanes();
        CQ_API bool Raycast(float pixelX, float pixelY, HitResult& out);   // screen pixels, top-left origin
        // The camera image (sRGB RGBA8, cropped to the screen's aspect ratio): the scene's background; 0
        // if none
        CQ_API uint32_t BackgroundTexture();
        CQ_API uint64_t FramesUpdated();
#if !defined(__ANDROID__) && !defined(CQ_PLATFORM_IOS)
        // Tests on a computer: a picture in the place of the camera picture, sliding from one offset to another (picture pixels, step per frame);
        // an empty file name ends it
        CQ_API void SetTestPicture(const std::string& file, float from, float to, float step);
#endif
    }
}
