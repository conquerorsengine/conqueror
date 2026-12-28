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
        // What a found surface is. ARKit names some of its planes itself, ARCore none: the engine finds out (XR/ARSurfaces.h)
        enum class SurfaceLabel : int { Other = 0, Floor, Raised, Wall, Ceiling };

        struct Plane
        {
            uint64_t Id = 0;
            glm::vec3 Position{ 0.0f };          // centre (ARCore world space, metres)
            glm::quat Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };   // local +Y = the plane normal
            float ExtentX = 0.0f, ExtentZ = 0.0f;
            int Type = 0;                         // 0 horizontal facing up (floor, table), 1 horizontal facing down (ceiling), 2 vertical (wall)
            std::vector<glm::vec2> Polygon;       // local XZ boundary
            SurfaceLabel Label = SurfaceLabel::Other;
            SurfaceLabel Hint = SurfaceLabel::Other;   // the device's own name for it (ARKit), Other if it has none
            bool Estimated = false;               // the engine found it in the feature points, the device has no plane there yet
        };

        // The floor of the room: one surface at one height, however many planes the device found it in
        struct Floor
        {
            bool Known = false;
            bool Estimated = false;               // from the feature points only, no plane was found there yet
            float Height = 0.0f;
            float Area = 0.0f;                    // m2
            std::vector<std::vector<glm::vec2>> Outline;   // world x and z, one closed line per separate piece
            uint64_t Version = 0;                 // counts the changes
        };

        // The light of the room in the camera picture. Intensity 1: the picture is as bright as middle grey (a normally lit room), linear
        struct LightEstimate
        {
            bool Valid = false;
            float Intensity = 1.0f;
            glm::vec3 Color{ 1.0f };              // linear, green = 1
        };

        enum class AnchorState : int { None = 0, Tracking, Paused };

        struct HitResult
        {
            glm::vec3 Point{ 0.0f };
            glm::vec3 Normal{ 0.0f, 1.0f, 0.0f };
            uint64_t PlaneId = 0;
            float Distance = 0.0f;
            bool Floor = false;       // RaycastSurface: it is the floor of the room
            bool Found = true;        // RaycastSurface: something was found at this very place, not only the floor carried on
            // RaycastSurface: what can stand there. Floor: the floor of the room as the camera pictures show it. Raised: a table, a bed, a box. None: nothing is known
            // there, or the place lies behind a wall or in a mirror
            enum class Ground : int { None = 0, Floor, Raised } Stands = Ground::None;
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
        // Why the tracking is "Limited": "", "InsufficientLight", "ExcessiveMotion", "InsufficientFeatures", "CameraUnavailable", "Relocalizing", "BadState"
        CQ_API const std::string& GetTrackingFailure();
        CQ_API bool CameraPose(glm::vec3& position, glm::quat& rotation);
        CQ_API float CameraFovY();               // degrees (the physical camera's vertical field of view)
        CQ_API const std::vector<Plane>& GetPlanes();
        CQ_API uint64_t PlanesVersion();         // changes only when a plane did: nothing has to be built again in the other frames
        CQ_API const Floor& GetFloor();
        CQ_API const LightEstimate& GetLightEstimate();
        // A fixed place in the real world. The device corrects its idea of the room while it moves; what stands at an anchor moves with the
        // correction instead of sliding over the floor. On a found plane it follows that plane. 0: none could be made
        CQ_API uint64_t CreateAnchor(const glm::vec3& position, const glm::quat& rotation);
        CQ_API AnchorState AnchorPose(uint64_t anchor, glm::vec3& position, glm::quat& rotation);
        CQ_API void RemoveAnchor(uint64_t anchor);
        CQ_API bool Raycast(float pixelX, float pixelY, HitResult& out);   // screen pixels, top-left origin
        // What a ray of the world meets: the surface something would stand on there. Raycast knows only the inside of the planes the device reports; this
        // one also asks the feature points, so it answers seconds earlier and beside a plane's outline (XR/ARSurfaces.h). reach: how far the floor goes on (m)
        CQ_API bool RaycastSurface(const glm::vec3& origin, const glm::vec3& direction, float reach, HitResult& out);
        // The camera image (sRGB RGBA8, cropped to the screen's aspect ratio): the scene's background; 0
        // if none
        CQ_API uint32_t BackgroundTexture();
        CQ_API uint64_t FramesUpdated();
#if !defined(__ANDROID__) && !defined(CQ_PLATFORM_IOS)
        // Tests on a computer: a picture in the place of the camera picture, sliding from one offset to another (picture pixels, step per frame);
        // an empty file name ends it
        CQ_API void SetTestPicture(const std::string& file, float from, float to, float step);
        // ... and a device in the place of the phone: what is written here is what the AR functions report (the automation command ar_device)
        struct TestDevice
        {
            std::string State = "Tracking", Failure;
            glm::vec3 CameraPosition{ 0.0f, 1.4f, 0.0f };
            glm::quat CameraRotation{ 1.0f, 0.0f, 0.0f, 0.0f };
            float FovY = 50.0f;
            std::vector<Plane> Planes;
            std::vector<glm::vec4> Points;       // feature points, w: confidence
            std::vector<int32_t> PointIds;       // their numbers, empty: numbered from 0
            std::string Picture;                 // a file: what the camera sees from here (FovY from top to bottom)
            LightEstimate Light;
            glm::vec3 Correction{ 0.0f };        // the device's correction of its position since the anchors were made
        };
        CQ_API TestDevice* Test(bool create = false);
        CQ_API void EndTest();
#endif
    }
}
