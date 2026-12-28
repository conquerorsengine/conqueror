#include "ARCore.h"
#include "ARFloor.h"
#include "ARSurfaces.h"

#include "Core/Logging/Log.h"
#include "Core/Project/Project.h"
#if !defined(__ANDROID__) && !defined(CQ_PLATFORM_IOS)
#include "Renderer/RHI/Shader.h"
#include "Renderer/RHI/Texture.h"

#include <glad/glad.h>
#include <stb_image.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <unordered_map>

#if defined(__ANDROID__)
    #include "Core/Application.h"
    #include "Platform/Android/AndroidPlatform.h"

    #include <glad/glad.h>
    #include <GLFW/glfw3.h>
    #include <android_native_app_glue.h>
    #include <dlfcn.h>
    #include <jni.h>
#elif defined(CQ_PLATFORM_IOS)
    // iPhone / iPad: the same AR functions with Apple ARKit (Platform/iOS/ARKitSession.mm, 256)
    #include "XR/ARKitBridge.h"
#endif

namespace Conqueror::ARCore
{
    namespace
    {
        std::string s_State = "Unavailable";
        std::string s_Error;
        std::string s_Failure;
        std::vector<Plane> s_Planes;
        SurfaceMap s_Surfaces;
        FloorFinder s_Finder;          // the floor in the camera pictures
        Floor s_Floor;                 // what both together say
        uint32_t s_FinderVersion = 0;
        uint64_t s_SurfacesVersion = 0;
        LightEstimate s_Light;
        uint64_t s_PlanesVersion = 0, s_PlanesSignature = 0;
        std::chrono::steady_clock::time_point s_LastUpdate{};

        void ForgetRoom()
        {
            s_Planes.clear();
            s_Surfaces.Reset();
            s_Finder.Reset();
            const uint64_t version = s_Floor.Version + 1;
            s_Floor = {};
            s_Floor.Version = version;
            s_Light = {};
            s_Failure.clear();
            ++s_PlanesVersion;
            s_PlanesSignature = 0;
            s_LastUpdate = {};
        }

        double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

        // A picture of the camera for the floor search. shrink() makes it: it is only called when the device has moved enough for a new one
        template<typename Shrink>
        void AddPicture(const glm::vec3& position, const glm::mat3& orientation, Shrink&& shrink)
        {
            const double time = Now();
            if (!s_Finder.Wants(position, PictureRotation(orientation), time))
                return;
            const Floor& floor = s_Surfaces.GetFloor();
            GreyPicture picture = shrink(time);
            if (!picture.Pixels.empty())
                s_Finder.Add(std::move(picture), floor.Known ? &floor.Height : nullptr);
        }

        // The planes and feature points give the floor's height, the camera pictures its shape. A lower floor that only the pictures show is the floor
        void JoinFloor()
        {
            const Floor& points = s_Surfaces.GetFloor();
            const FloorFinder::Result& seen = s_Finder.Update();
            const bool shape = seen.HeightKnown && seen.Area > 0.25f, lower = shape && points.Known && seen.Height < points.Height - 0.2f;
            s_Floor.Known = points.Known || shape;
            s_Floor.Estimated = points.Known ? points.Estimated : true;
            s_Floor.Height = points.Known && !lower ? points.Height : seen.Height;
            const bool take = shape && std::abs(seen.Height - s_Floor.Height) < 0.12f;
            if (take ? seen.Version != s_FinderVersion : points.Version != s_SurfacesVersion)
            {
                s_FinderVersion = take ? seen.Version : 0;
                s_SurfacesVersion = take ? 0 : points.Version;
                s_Floor.Outline = take ? seen.Outline : points.Outline;
                s_Floor.Area = take ? seen.Area : points.Area;
                ++s_Floor.Version;
            }
        }

        // A wall the device found stands between the camera and this place
        bool BehindWall(const glm::vec3& origin, const glm::vec3& point)
        {
            for (const Plane& plane : s_Planes)
            {
                if (plane.Type != 2 || plane.Polygon.size() < 3)
                    continue;
                const glm::vec3 normal = plane.Rotation * glm::vec3(0.0f, 1.0f, 0.0f), way = point - origin;
                const float slope = glm::dot(way, normal);
                if (std::abs(slope) < 1e-4f)
                    continue;
                const float t = glm::dot(plane.Position - origin, normal) / slope;
                if (t <= 0.0f || (1.0f - t) * glm::length(way) < 0.08f)
                    continue;
                // The found part of the wall reaches down to the floor, also where the device has not seen it
                const glm::vec3 across = glm::normalize(glm::cross(normal, glm::vec3(0.0f, 1.0f, 0.0f)) + glm::vec3(1e-6f, 0.0f, 0.0f)), cut = origin + way * t;
                float low = 1e9f, high = -1e9f, top = -1e9f;
                for (const glm::vec2& v : plane.Polygon)
                {
                    const glm::vec3 p = plane.Position + plane.Rotation * glm::vec3(v.x, 0.0f, v.y);
                    low = std::min(low, glm::dot(p, across));
                    high = std::max(high, glm::dot(p, across));
                    top = std::max(top, p.y);
                }
                const float side = glm::dot(cut, across);
                if (side > low - 0.02f && side < high + 0.02f && cut.y < top + 0.02f)
                    return true;
            }
            return false;
        }

        // The part all devices share, after a new frame: which plane is the floor, did a plane change, the light without flicker
        void AfterUpdate(const glm::vec3& camera, const LightEstimate& light)
        {
            const auto now = std::chrono::steady_clock::now();
            const float seconds = s_LastUpdate.time_since_epoch().count() == 0 ? 1.0f / 30.0f
                                                                                : std::clamp(std::chrono::duration<float>(now - s_LastUpdate).count(), 0.0f, 0.25f);
            s_LastUpdate = now;
            s_Surfaces.Update(s_Planes, camera, seconds);
            JoinFloor();
            for (Plane& plane : s_Planes)
                if (plane.Type == 0 && s_Floor.Known)
                    plane.Label = std::abs(plane.Position.y - s_Floor.Height) < 0.08f ? SurfaceLabel::Floor : plane.Label == SurfaceLabel::Floor ? SurfaceLabel::Raised : plane.Label;
            uint64_t signature = 1469598103934665603ull;
            const auto mix = [&signature](uint64_t v) { signature = (signature ^ v) * 1099511628211ull; };
            const auto place = [&mix](float v) { mix((uint64_t)(int64_t)std::lround(v * 500.0f)); };   // 2 mm
            for (const Plane& plane : s_Planes)
            {
                mix(plane.Id);
                mix((uint64_t)plane.Label);
                for (int i = 0; i < 3; ++i)
                    place(plane.Position[i]);
                for (int i = 0; i < 4; ++i)
                    place(plane.Rotation[i]);
                for (const glm::vec2& v : plane.Polygon)
                {
                    place(v.x);
                    place(v.y);
                }
            }
            if (signature != s_PlanesSignature)
            {
                s_PlanesSignature = signature;
                ++s_PlanesVersion;
            }
            if (light.Valid)
            {
                const float k = s_Light.Valid ? 1.0f - std::exp(-seconds * 3.0f) : 1.0f;
                s_Light.Intensity = glm::mix(s_Light.Intensity, light.Intensity, k);
                s_Light.Color = glm::mix(s_Light.Color, light.Color, k);
                s_Light.Valid = true;
            }
        }
    }

    bool WantedAtStartup()
    {
#if defined(__ANDROID__)
        if (const char* env = std::getenv("CQ_ARCORE"))
            return env[0] == '1';
        return Project::GetActive() && Project::GetActive()->GetConfig().XR.ARCore;
#elif defined(CQ_PLATFORM_IOS)
        // XR Plug-in Management > ARKit (the iOS tab); CQ_ARKIT=1 forces it
        if (const char* env = std::getenv("CQ_ARKIT"))
            return env[0] == '1';
        return Project::GetActive() && Project::GetActive()->GetConfig().XR.ARKit;
#else
        return false;
#endif
    }

    const std::string& GetTrackingState() { return s_State; }
    const std::string& GetError() { return s_Error; }
    const std::string& GetTrackingFailure() { return s_Failure; }
    const std::vector<Plane>& GetPlanes() { return s_Planes; }
    uint64_t PlanesVersion() { return s_PlanesVersion; }
    const Floor& GetFloor() { return s_Floor; }
    const LightEstimate& GetLightEstimate() { return s_Light; }
    bool RaycastSurface(const glm::vec3& origin, const glm::vec3& direction, float reach, HitResult& out)
    {
        using Ground = HitResult::Ground;
        if (!IsRunning() || glm::dot(direction, direction) < 1e-8f)
            return false;
        const glm::vec3 way = glm::normalize(direction);
        SurfaceHit hit;
        const bool met = s_Surfaces.Hit(s_Planes, origin, way, reach, hit);
        // Where the ray meets the floor
        const FloorFinder::Result& seen = s_Finder.Get();
        glm::vec3 floor(0.0f);
        bool onFloor = false, sure = false;
        if (s_Floor.Known && way.y < -0.02f && s_Floor.Height < origin.y - 0.2f)
        {
            floor = origin + way * ((s_Floor.Height - origin.y) / way.y);
            if (glm::distance(glm::vec2(floor.x, floor.z), glm::vec2(origin.x, origin.z)) <= reach && !BehindWall(origin, floor))
            {
                sure = FloorFinder::Inside(seen, floor.x, floor.z);
                onFloor = sure || FloorFinder::Allows(seen, origin, floor.x, floor.z);
                // Before the pictures have said anything about this place: a plane of the device. Without pictures (a device that gives none) the feature points
                for (const Plane& plane : s_Planes)
                    onFloor = onFloor || (plane.Type == 0 && (!plane.Estimated || !seen.HeightKnown) && plane.Label == SurfaceLabel::Floor && !FloorFinder::Blocked(seen, floor.x, floor.z) &&
                                          InsidePlane(plane, floor.x, floor.z));
            }
        }
        // Something higher stands in the way of the ray: a found plane, or many points where the pictures do not show the floor
        const bool raised = met && !hit.Floor && hit.Local && hit.Point.y > s_Floor.Height + 0.05f && (hit.PlaneId != 0 || (!sure && hit.Support > 1.5f)) &&
                            !BehindWall(origin, hit.Point);
        if (!met && !onFloor)
            return false;
        out = {};
        out.Point = onFloor && !raised ? floor : hit.Point;
        out.Normal = { 0.0f, 1.0f, 0.0f };
        out.PlaneId = onFloor && !raised && !hit.Floor ? 0 : hit.PlaneId;
        out.Distance = glm::distance(out.Point, origin);
        out.Floor = !raised && (onFloor || hit.Floor);
        out.Found = raised || sure || (met && hit.Local);
        out.Stands = raised ? Ground::Raised : onFloor ? Ground::Floor : Ground::None;
        return true;
    }

#if defined(CQ_PLATFORM_IOS)
    bool Start()
    {
        ForgetRoom();
        const bool ok = ARKitBridge::Start(s_State, s_Error);
        if (!ok)
            CQ_CORE_WARN("[ARKit] {0}", s_Error);
        return ok;
    }
    void Stop()
    {
        ARKitBridge::Stop();
        ForgetRoom();
        s_State = "Unavailable";
    }
    void Update()
    {
        const uint64_t before = ARKitBridge::FramesUpdated();
        ARKitBridge::Room room;
        ARKitBridge::Update(s_State, s_Error, s_Failure, s_Planes, room);
        glm::vec3 position(0.0f);
        glm::quat rotation(1.0f, 0.0f, 0.0f, 0.0f);
        if (ARKitBridge::FramesUpdated() == before || !ARKitBridge::CameraPose(position, rotation))
            return;
        if (!room.Points.empty())
            s_Surfaces.AddPoints(&room.Points[0].x, room.Ids.data(), (int)room.Points.size(), position);
        ARKitBridge::CameraFrame([](const ARKitBridge::Frame& frame) {
            AddPicture(frame.Position, frame.Orientation, [&frame](double time) {
                return ShrinkPicture(frame.Pixels, frame.Width, frame.Height, frame.RowBytes, 1, frame.Focal, frame.Center, frame.Position, frame.Orientation, time);
            });
        });
        AfterUpdate(position, room.Light);
    }
    uint64_t CreateAnchor(const glm::vec3& position, const glm::quat& rotation) { return ARKitBridge::CreateAnchor(position, rotation); }
    AnchorState AnchorPose(uint64_t anchor, glm::vec3& position, glm::quat& rotation) { return ARKitBridge::AnchorPose(anchor, position, rotation); }
    void RemoveAnchor(uint64_t anchor) { ARKitBridge::RemoveAnchor(anchor); }
    bool IsRunning() { return ARKitBridge::IsRunning(); }
    bool CameraPose(glm::vec3& position, glm::quat& rotation) { return ARKitBridge::CameraPose(position, rotation); }
    float CameraFovY() { return ARKitBridge::CameraFovY(); }
    bool Raycast(float pixelX, float pixelY, HitResult& out) { return ARKitBridge::Raycast(pixelX, pixelY, out); }
    uint32_t BackgroundTexture() { return ARKitBridge::BackgroundTexture(); }
    uint64_t FramesUpdated() { return ARKitBridge::FramesUpdated(); }
#elif !defined(__ANDROID__)
    // No device here. A test (ar_camera_image) puts a sliding picture in the place of the phone's camera picture
    namespace
    {
        struct TestFeed
        {
            std::shared_ptr<Texture2D> Picture;
            std::shared_ptr<Shader> Program;
            float At = 0.0f, To = 0.0f, Step = 0.0f;   // picture pixels
            GLuint Texture = 0, Framebuffer = 0, VAO = 0;
        };
        TestFeed* s_Test = nullptr;   // deleted by "off" while the graphics context lives, never by the end of the process
        uint64_t s_TestFrames = 0;
        struct TestAnchor { glm::vec3 Position; glm::quat Rotation; };
        std::unique_ptr<TestDevice> s_Device;
        std::unordered_map<uint64_t, TestAnchor> s_TestAnchors;
        uint64_t s_NextTestAnchor = 1;
    }
    TestDevice* Test(bool create)
    {
        if (!s_Device && create)
        {
            s_Device = std::make_unique<TestDevice>();
            ForgetRoom();
        }
        return s_Device.get();
    }
    void EndTest()
    {
        s_Device.reset();
        s_TestAnchors.clear();
        ForgetRoom();
        s_State = "Unavailable";
    }
    void SetTestPicture(const std::string& file, float from, float to, float step)
    {
        if (s_Test)
        {
            glDeleteFramebuffers(1, &s_Test->Framebuffer);
            glDeleteTextures(1, &s_Test->Texture);
            glDeleteVertexArrays(1, &s_Test->VAO);
            delete s_Test;
            s_Test = nullptr;
        }
        if (file.empty())
            return;
        s_Test = new TestFeed;
        s_Test->Picture = Texture2D::Create(file);
        s_Test->At = from;
        s_Test->To = to;
        s_Test->Step = step;
    }
    bool Start() { s_State = "Unavailable"; s_Error = "ARCore runs on Android phones and tablets, ARKit on iPhone and iPad"; return false; }
    void Stop()
    {
        SetTestPicture("", 0.0f, 0.0f, 0.0f);
        EndTest();
    }
    void Update()
    {
        if (s_Device)
        {
            s_State = s_Device->State;
            s_Failure = s_Device->Failure;
            s_Planes = s_Device->Planes;
            if (!s_Device->Points.empty())
                s_Surfaces.AddPoints(&s_Device->Points[0].x, s_Device->PointIds.size() == s_Device->Points.size() ? s_Device->PointIds.data() : nullptr,
                                     (int)s_Device->Points.size(), s_Device->CameraPosition);
            if (!s_Device->Picture.empty())
                AddPicture(s_Device->CameraPosition, glm::mat3_cast(s_Device->CameraRotation), [](double time) {
                    int width = 0, height = 0, channels = 0;
                    stbi_uc* pixels = stbi_load(s_Device->Picture.c_str(), &width, &height, &channels, 1);
                    if (!pixels)
                        return GreyPicture{};
                    const float focal = 0.5f * (float)height / std::tan(glm::radians(s_Device->FovY) * 0.5f);
                    GreyPicture picture = ShrinkPicture(pixels, width, height, width, 1, glm::vec2(focal), 0.5f * glm::vec2((float)width - 1.0f, (float)height - 1.0f),
                                                        s_Device->CameraPosition, glm::mat3_cast(s_Device->CameraRotation), time);
                    stbi_image_free(pixels);
                    return picture;
                });
            AfterUpdate(s_Device->CameraPosition, s_Device->Light);
        }
        if (!s_Test)
            return;
        if (!s_Test->Program)
            s_Test->Program = Shader::Create("ARTestPicture", R"(
                #version 450 core
                out vec2 v_UV;
                void main()
                {
                    v_UV = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
                    gl_Position = vec4(v_UV * 2.0 - 1.0, 0.0, 1.0);
                }
            )", R"(
                #version 450 core
                in vec2 v_UV;
                layout(location = 0) out vec4 o_Color;
                uniform sampler2D u_Picture;
                uniform float u_Shift;
                void main() { o_Color = vec4(texture(u_Picture, vec2(fract(v_UV.x + u_Shift), v_UV.y)).rgb, 1.0); }
            )");
        const GLsizei w = (GLsizei)s_Test->Picture->GetWidth(), h = (GLsizei)s_Test->Picture->GetHeight();
        if (!s_Test->Texture)
        {
            glCreateTextures(GL_TEXTURE_2D, 1, &s_Test->Texture);
            glTextureStorage2D(s_Test->Texture, 1, GL_RGBA8, w, h);
            glTextureParameteri(s_Test->Texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTextureParameteri(s_Test->Texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTextureParameteri(s_Test->Texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(s_Test->Texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glCreateFramebuffers(1, &s_Test->Framebuffer);
            glNamedFramebufferTexture(s_Test->Framebuffer, GL_COLOR_ATTACHMENT0, s_Test->Texture, 0);
            glCreateVertexArrays(1, &s_Test->VAO);
        }
        GLint framebuffer = 0, viewport[4] = {}, vao = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
        glBindFramebuffer(GL_FRAMEBUFFER, s_Test->Framebuffer);
        glViewport(0, 0, w, h);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        s_Test->Program->Bind();
        s_Test->Program->SetInt("u_Picture", 0);
        s_Test->Program->SetFloat("u_Shift", s_Test->At / (float)w);
        s_Test->Picture->Bind(0);
        glBindVertexArray(s_Test->VAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray((GLuint)vao);
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)framebuffer);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        ++s_TestFrames;
        s_Test->At = s_Test->Step >= 0.0f ? std::min(s_Test->At + s_Test->Step, s_Test->To) : std::max(s_Test->At + s_Test->Step, s_Test->To);
    }
    bool IsRunning() { return s_Device != nullptr; }
    bool CameraPose(glm::vec3& position, glm::quat& rotation)
    {
        if (!s_Device)
            return false;
        position = s_Device->CameraPosition;
        rotation = s_Device->CameraRotation;
        return true;
    }
    float CameraFovY() { return s_Device ? s_Device->FovY : 0.0f; }
    bool Raycast(float, float, HitResult&) { return false; }
    uint64_t CreateAnchor(const glm::vec3& position, const glm::quat& rotation)
    {
        if (!s_Device)
            return 0;
        s_TestAnchors[s_NextTestAnchor] = { position - s_Device->Correction, rotation };
        return s_NextTestAnchor++;
    }
    AnchorState AnchorPose(uint64_t anchor, glm::vec3& position, glm::quat& rotation)
    {
        const auto it = s_TestAnchors.find(anchor);
        if (!s_Device || it == s_TestAnchors.end())
            return AnchorState::None;
        position = it->second.Position + s_Device->Correction;
        rotation = it->second.Rotation;
        return s_Device->State == "Tracking" ? AnchorState::Tracking : AnchorState::Paused;
    }
    void RemoveAnchor(uint64_t anchor) { s_TestAnchors.erase(anchor); }
    uint32_t BackgroundTexture() { return s_Test ? s_Test->Texture : 0; }
    uint64_t FramesUpdated() { return s_TestFrames; }
#else
    namespace
    {
        // ------------------------------------------------------------ ARCore C API (our own declarations for interop;
        // Google's header is not in the repository). The types are opaque, the enums int32_t (arcore_c_api.h AR_DEFINE_ENUM)
        struct ArSession; struct ArConfig; struct ArFrame; struct ArCamera; struct ArPose; struct ArTrackable; struct ArTrackableList;
        struct ArHitResult; struct ArHitResultList; struct ArAnchor; struct ArPointCloud; struct ArLightEstimate; struct ArImage; struct ArCameraIntrinsics;
        using ArStatus = int32_t;
        constexpr int32_t AR_SUCCESS = 0, AR_ERROR_SESSION_PAUSED = -3, AR_ERROR_CAMERA_PERMISSION_NOT_GRANTED = -9;
        constexpr int32_t AR_AVAILABILITY_UNKNOWN_CHECKING = 1, AR_AVAILABILITY_SUPPORTED_NOT_INSTALLED = 201,
                          AR_AVAILABILITY_SUPPORTED_APK_TOO_OLD = 202, AR_AVAILABILITY_SUPPORTED_INSTALLED = 203;
        constexpr int32_t AR_INSTALL_STATUS_INSTALLED = 0;
        constexpr int32_t AR_PLANE_FINDING_MODE_HORIZONTAL_AND_VERTICAL = 3, AR_LIGHT_ESTIMATION_MODE_AMBIENT_INTENSITY = 1,
                          AR_LIGHT_ESTIMATE_STATE_VALID = 1;
        constexpr int32_t AR_TRACKING_STATE_TRACKING = 0, AR_TRACKING_STATE_PAUSED = 1, AR_TRACKING_STATE_STOPPED = 2;
        constexpr int32_t AR_TRACKABLE_PLANE = 0x41520101;
        constexpr int32_t AR_COORDINATES_2D_TEXTURE_NORMALIZED = 1, AR_COORDINATES_2D_OPENGL_NORMALIZED_DEVICE_COORDINATES = 6;
        constexpr GLenum kTextureExternalOES = 0x8D65;

        #define CQ_AR_FUNCTIONS(X) \
            X(void, ArCoreApk_checkAvailability, (void*, void*, int32_t*)) \
            X(ArStatus, ArCoreApk_requestInstall, (void*, void*, int32_t, int32_t*)) \
            X(ArStatus, ArSession_create, (void*, void*, ArSession**)) \
            X(void, ArSession_destroy, (ArSession*)) \
            X(void, ArConfig_create, (const ArSession*, ArConfig**)) \
            X(void, ArConfig_destroy, (ArConfig*)) \
            X(void, ArConfig_setPlaneFindingMode, (const ArSession*, ArConfig*, int32_t)) \
            X(void, ArConfig_setLightEstimationMode, (const ArSession*, ArConfig*, int32_t)) \
            X(ArStatus, ArSession_configure, (ArSession*, const ArConfig*)) \
            X(ArStatus, ArSession_resume, (ArSession*)) \
            X(ArStatus, ArSession_pause, (ArSession*)) \
            X(void, ArSession_setCameraTextureName, (ArSession*, uint32_t)) \
            X(void, ArSession_setDisplayGeometry, (ArSession*, int32_t, int32_t, int32_t)) \
            X(ArStatus, ArSession_update, (ArSession*, ArFrame*)) \
            X(void, ArFrame_create, (const ArSession*, ArFrame**)) \
            X(void, ArFrame_destroy, (ArFrame*)) \
            X(void, ArFrame_acquireCamera, (const ArSession*, const ArFrame*, ArCamera**)) \
            X(void, ArCamera_release, (ArCamera*)) \
            X(void, ArCamera_getTrackingState, (const ArSession*, const ArCamera*, int32_t*)) \
            X(void, ArCamera_getDisplayOrientedPose, (const ArSession*, const ArCamera*, ArPose*)) \
            X(void, ArCamera_getProjectionMatrix, (const ArSession*, const ArCamera*, float, float, float*)) \
            X(void, ArFrame_transformCoordinates2d, (const ArSession*, const ArFrame*, int32_t, int32_t, const float*, int32_t, float*)) \
            X(void, ArTrackableList_create, (const ArSession*, ArTrackableList**)) \
            X(void, ArTrackableList_destroy, (ArTrackableList*)) \
            X(void, ArSession_getAllTrackables, (const ArSession*, int32_t, ArTrackableList*)) \
            X(void, ArTrackableList_getSize, (const ArSession*, const ArTrackableList*, int32_t*)) \
            X(void, ArTrackableList_acquireItem, (const ArSession*, const ArTrackableList*, int32_t, ArTrackable**)) \
            X(void, ArTrackable_release, (ArTrackable*)) \
            X(void, ArTrackable_getTrackingState, (const ArSession*, const ArTrackable*, int32_t*)) \
            X(void, ArTrackable_getType, (const ArSession*, const ArTrackable*, int32_t*)) \
            X(void, ArPlane_acquireSubsumedBy, (const ArSession*, const ArTrackable*, ArTrackable**)) \
            X(void, ArPlane_getType, (const ArSession*, const ArTrackable*, int32_t*)) \
            X(void, ArPlane_getCenterPose, (const ArSession*, const ArTrackable*, ArPose*)) \
            X(void, ArPlane_getExtentX, (const ArSession*, const ArTrackable*, float*)) \
            X(void, ArPlane_getExtentZ, (const ArSession*, const ArTrackable*, float*)) \
            X(void, ArPlane_getPolygonSize, (const ArSession*, const ArTrackable*, int32_t*)) \
            X(void, ArPlane_getPolygon, (const ArSession*, const ArTrackable*, float*)) \
            X(void, ArPlane_isPoseInPolygon, (const ArSession*, const ArTrackable*, const ArPose*, int32_t*)) \
            X(void, ArPose_create, (const ArSession*, const float*, ArPose**)) \
            X(void, ArPose_destroy, (ArPose*)) \
            X(void, ArPose_getPoseRaw, (const ArSession*, const ArPose*, float*)) \
            X(void, ArFrame_hitTest, (const ArSession*, const ArFrame*, float, float, ArHitResultList*)) \
            X(void, ArHitResultList_create, (const ArSession*, ArHitResultList**)) \
            X(void, ArHitResultList_destroy, (ArHitResultList*)) \
            X(void, ArHitResultList_getSize, (const ArSession*, const ArHitResultList*, int32_t*)) \
            X(void, ArHitResultList_getItem, (const ArSession*, const ArHitResultList*, int32_t, ArHitResult*)) \
            X(void, ArHitResult_create, (const ArSession*, ArHitResult**)) \
            X(void, ArHitResult_destroy, (ArHitResult*)) \
            X(void, ArHitResult_getHitPose, (const ArSession*, const ArHitResult*, ArPose*)) \
            X(void, ArHitResult_acquireTrackable, (const ArSession*, const ArHitResult*, ArTrackable**)) \
            X(void, ArFrame_getTimestamp, (const ArSession*, const ArFrame*, int64_t*)) \
            X(void, ArCamera_getTrackingFailureReason, (const ArSession*, const ArCamera*, int32_t*)) \
            X(ArStatus, ArSession_acquireNewAnchor, (ArSession*, const ArPose*, ArAnchor**)) \
            X(ArStatus, ArTrackable_acquireNewAnchor, (ArSession*, ArTrackable*, ArPose*, ArAnchor**)) \
            X(void, ArAnchor_getPose, (const ArSession*, const ArAnchor*, ArPose*)) \
            X(void, ArAnchor_getTrackingState, (const ArSession*, const ArAnchor*, int32_t*)) \
            X(void, ArAnchor_detach, (ArSession*, ArAnchor*)) \
            X(void, ArAnchor_release, (ArAnchor*)) \
            X(ArStatus, ArFrame_acquirePointCloud, (const ArSession*, const ArFrame*, ArPointCloud**)) \
            X(void, ArPointCloud_getNumberOfPoints, (const ArSession*, const ArPointCloud*, int32_t*)) \
            X(void, ArPointCloud_getData, (const ArSession*, const ArPointCloud*, const float**)) \
            X(void, ArPointCloud_getPointIds, (const ArSession*, const ArPointCloud*, const int32_t**)) \
            X(void, ArPointCloud_getTimestamp, (const ArSession*, const ArPointCloud*, int64_t*)) \
            X(void, ArPointCloud_release, (ArPointCloud*)) \
            X(void, ArLightEstimate_create, (const ArSession*, ArLightEstimate**)) \
            X(void, ArLightEstimate_destroy, (ArLightEstimate*)) \
            X(void, ArFrame_getLightEstimate, (const ArSession*, const ArFrame*, ArLightEstimate*)) \
            X(void, ArLightEstimate_getState, (const ArSession*, const ArLightEstimate*, int32_t*)) \
            X(void, ArLightEstimate_getColorCorrection, (const ArSession*, const ArLightEstimate*, float*)) \
            X(void, ArCamera_getPose, (const ArSession*, const ArCamera*, ArPose*)) \
            X(void, ArCamera_getImageIntrinsics, (const ArSession*, const ArCamera*, ArCameraIntrinsics*)) \
            X(void, ArCameraIntrinsics_create, (const ArSession*, ArCameraIntrinsics**)) \
            X(void, ArCameraIntrinsics_destroy, (ArCameraIntrinsics*)) \
            X(void, ArCameraIntrinsics_getFocalLength, (const ArSession*, const ArCameraIntrinsics*, float*, float*)) \
            X(void, ArCameraIntrinsics_getPrincipalPoint, (const ArSession*, const ArCameraIntrinsics*, float*, float*)) \
            X(ArStatus, ArFrame_acquireCameraImage, (ArSession*, ArFrame*, ArImage**)) \
            X(void, ArImage_getWidth, (const ArSession*, const ArImage*, int32_t*)) \
            X(void, ArImage_getHeight, (const ArSession*, const ArImage*, int32_t*)) \
            X(void, ArImage_getPlaneRowStride, (const ArSession*, const ArImage*, int32_t, int32_t*)) \
            X(void, ArImage_getPlanePixelStride, (const ArSession*, const ArImage*, int32_t, int32_t*)) \
            X(void, ArImage_getPlaneData, (const ArSession*, const ArImage*, int32_t, const uint8_t**, int32_t*)) \
            X(void, ArImage_release, (ArImage*))
        struct Api
        {
            #define CQ_AR_MEMBER(ret, name, args) ret (*name) args = nullptr;
            CQ_AR_FUNCTIONS(CQ_AR_MEMBER)
            #undef CQ_AR_MEMBER
        } s_Api;
        void* s_Lib = nullptr;

        ArSession* s_Session = nullptr;
        ArFrame* s_Frame = nullptr;
        ArPose* s_Pose = nullptr;
        ArLightEstimate* s_LightEstimate = nullptr;
        std::unordered_map<uint64_t, ArAnchor*> s_Anchors;
        uint64_t s_NextAnchor = 1;
        int64_t s_FrameTime = 0, s_PointsTime = 0;   // of the camera picture / the points read last
        bool s_Running = false;
        bool s_Requested = false;            // Start was called (may be waiting for permission / installation)
        bool s_PermissionAsked = false, s_InstallAsked = false;
        std::chrono::steady_clock::time_point s_NextTry{};
        uint64_t s_Frames = 0;

        // Camera: external (OES) texture -> an RGBA8 texture at the screen ratio
        GLuint s_CameraTexture = 0, s_ColorTexture = 0, s_Fbo = 0, s_Program = 0, s_Vao = 0;
        GLint s_UVLocation = -1;
        int s_TexW = 0, s_TexH = 0, s_DisplayW = 0, s_DisplayH = 0, s_Rotation = -1;
        bool s_HasImage = false;
        glm::vec3 s_CamPos{ 0.0f };
        glm::quat s_CamRot{ 1.0f, 0.0f, 0.0f, 0.0f };
        bool s_CamValid = false;
        float s_FovY = 60.0f;

        android_app* App() { return Android::GetApp(); }

        JNIEnv* Env()
        {
            android_app* app = App();
            if (!app || !app->activity || !app->activity->vm)
                return nullptr;
            JNIEnv* env = nullptr;
            if (app->activity->vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK)
                app->activity->vm->AttachCurrentThread(&env, nullptr);
            return env;
        }

        void ClearJniException(JNIEnv* env)
        {
            if (env && env->ExceptionCheck())
            {
                env->ExceptionDescribe();
                env->ExceptionClear();
            }
        }

        // Camera permission (the Android 6+ run-time permission): asked once if missing, then checked again
        // every second
        bool HasCameraPermission(JNIEnv* env)
        {
            jobject activity = App()->activity->clazz;
            jclass cls = env->GetObjectClass(activity);
            jmethodID check = env->GetMethodID(cls, "checkSelfPermission", "(Ljava/lang/String;)I");
            jstring perm = env->NewStringUTF("android.permission.CAMERA");
            const jint granted = check ? env->CallIntMethod(activity, check, perm) : -1;
            ClearJniException(env);
            if (granted != 0 && !s_PermissionAsked)
            {
                s_PermissionAsked = true;
                jmethodID request = env->GetMethodID(cls, "requestPermissions", "([Ljava/lang/String;I)V");
                jobjectArray arr = env->NewObjectArray(1, env->FindClass("java/lang/String"), perm);
                if (request)
                    env->CallVoidMethod(activity, request, arr, (jint)1);
                ClearJniException(env);
                env->DeleteLocalRef(arr);
            }
            env->DeleteLocalRef(perm);
            env->DeleteLocalRef(cls);
            return granted == 0;
        }

        // Display rotation (Display.getRotation): the camera image and the projection rotate with
        // it
        int DisplayRotation(JNIEnv* env)
        {
            jobject activity = App()->activity->clazz;
            jclass cls = env->GetObjectClass(activity);
            jmethodID getWm = env->GetMethodID(cls, "getWindowManager", "()Landroid/view/WindowManager;");
            jobject wm = getWm ? env->CallObjectMethod(activity, getWm) : nullptr;
            int rotation = 0;
            if (wm)
            {
                jclass wmCls = env->GetObjectClass(wm);
                jmethodID getDisplay = env->GetMethodID(wmCls, "getDefaultDisplay", "()Landroid/view/Display;");
                jobject display = getDisplay ? env->CallObjectMethod(wm, getDisplay) : nullptr;
                if (display)
                {
                    jclass dCls = env->GetObjectClass(display);
                    jmethodID getRotation = env->GetMethodID(dCls, "getRotation", "()I");
                    rotation = getRotation ? env->CallIntMethod(display, getRotation) : 0;
                    env->DeleteLocalRef(dCls);
                    env->DeleteLocalRef(display);
                }
                env->DeleteLocalRef(wmCls);
                env->DeleteLocalRef(wm);
            }
            ClearJniException(env);
            env->DeleteLocalRef(cls);
            return rotation;
        }

        bool LoadLibrary()
        {
            if (s_Lib)
                return true;
            s_Lib = dlopen("libarcore_sdk_c.so", RTLD_NOW | RTLD_LOCAL);
            if (!s_Lib)
            {
                s_Error = "ARCore SDK library not in the APK (build with ARCore enabled)";
                return false;
            }
            bool ok = true;
            #define CQ_AR_LOAD(ret, name, args) \
                s_Api.name = reinterpret_cast<ret (*) args>(dlsym(s_Lib, #name)); \
                if (!s_Api.name) { ok = false; s_Error = std::string("ARCore SDK has no ") + #name; }
            CQ_AR_FUNCTIONS(CQ_AR_LOAD)
            #undef CQ_AR_LOAD
            return ok;
        }

        GLuint Compile(GLenum type, const char* source)
        {
            GLuint shader = glCreateShader(type);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint ok = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
            if (!ok)
            {
                char log[512] = "";
                glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
                CQ_CORE_ERROR("[ARCore] camera shader: {0}", log);
                glDeleteShader(shader);
                return 0;
            }
            return shader;
        }

        // Since the external texture needs the OES extension, GLSL ES directly instead of the engine's
        // shader pipeline (SPIR-V)
        bool CreateGpuObjects()
        {
            if (s_Program)
                return true;
            const char* vs = "#version 300 es\n"
                             "uniform vec2 u_UV[4];\n"
                             "out vec2 v_UV;\n"
                             "void main() {\n"
                             "    vec2 p = vec2(float(gl_VertexID & 1) * 2.0 - 1.0, float(gl_VertexID >> 1) * 2.0 - 1.0);\n"
                             "    v_UV = u_UV[gl_VertexID];\n"
                             "    gl_Position = vec4(p, 0.0, 1.0);\n"
                             "}\n";
            const char* fs = "#version 300 es\n"
                             "#extension GL_OES_EGL_image_external_essl3 : require\n"
                             "precision mediump float;\n"
                             "uniform samplerExternalOES u_Camera;\n"
                             "in vec2 v_UV;\n"
                             "out vec4 o_Color;\n"
                             "void main() { o_Color = vec4(texture(u_Camera, v_UV).rgb, 1.0); }\n";
            GLuint v = Compile(GL_VERTEX_SHADER, vs), f = Compile(GL_FRAGMENT_SHADER, fs);
            if (!v || !f)
                return false;
            s_Program = glCreateProgram();
            glAttachShader(s_Program, v);
            glAttachShader(s_Program, f);
            glLinkProgram(s_Program);
            glDeleteShader(v);
            glDeleteShader(f);
            GLint linked = 0;
            glGetProgramiv(s_Program, GL_LINK_STATUS, &linked);
            if (!linked)
            {
                glDeleteProgram(s_Program);
                s_Program = 0;
                return false;
            }
            s_UVLocation = glGetUniformLocation(s_Program, "u_UV");
            glGenTextures(1, &s_CameraTexture);
            glBindTexture(kTextureExternalOES, s_CameraTexture);
            glTexParameteri(kTextureExternalOES, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(kTextureExternalOES, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(kTextureExternalOES, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(kTextureExternalOES, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glBindTexture(kTextureExternalOES, 0);
            glGenVertexArrays(1, &s_Vao);
            return true;
        }

        void EnsureColorTarget(int w, int h)
        {
            if (s_ColorTexture && s_TexW == w && s_TexH == h)
                return;
            if (s_Fbo) glDeleteFramebuffers(1, &s_Fbo);
            if (s_ColorTexture) glDeleteTextures(1, &s_ColorTexture);
            glGenTextures(1, &s_ColorTexture);
            glBindTexture(GL_TEXTURE_2D, s_ColorTexture);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &s_Fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, s_Fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_ColorTexture, 0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            s_TexW = w;
            s_TexH = h;
        }

        // Session: availability, the ARCore installation if needed, the camera permission, creation
        // and configuration
        bool TryCreateSession()
        {
            JNIEnv* env = Env();
            if (!env)
            {
                s_Error = "no Java VM";
                return false;
            }
            void* activity = App()->activity->clazz;
            int32_t availability = AR_AVAILABILITY_UNKNOWN_CHECKING;
            s_Api.ArCoreApk_checkAvailability(env, activity, &availability);
            if (availability == AR_AVAILABILITY_UNKNOWN_CHECKING)
            {
                s_State = "Initializing";
                return false;
            }
            if (availability == AR_AVAILABILITY_SUPPORTED_NOT_INSTALLED || availability == AR_AVAILABILITY_SUPPORTED_APK_TOO_OLD)
            {
                // Installing Google Play Services for AR (the user is asked once)
                int32_t install = -1;
                s_Api.ArCoreApk_requestInstall(env, activity, s_InstallAsked ? 0 : 1, &install);
                ClearJniException(env);
                s_InstallAsked = true;
                if (install != AR_INSTALL_STATUS_INSTALLED)
                {
                    s_State = "Installing";
                    return false;
                }
            }
            else if (availability != AR_AVAILABILITY_SUPPORTED_INSTALLED)
            {
                s_State = "Unavailable";
                s_Error = "this device does not support ARCore (availability " + std::to_string(availability) + ")";
                return false;
            }
            if (!HasCameraPermission(env))
            {
                s_State = "Waiting for camera permission";
                return false;
            }
            const ArStatus created = s_Api.ArSession_create(env, activity, &s_Session);
            ClearJniException(env);
            if (created != AR_SUCCESS || !s_Session)
            {
                s_Session = nullptr;
                if (created == AR_ERROR_CAMERA_PERMISSION_NOT_GRANTED)
                {
                    s_State = "Waiting for camera permission";
                    return false;
                }
                // A fatal error (no camera, the device is not supported ...): not retried (ARCore can bring the process
                // down when retried after a half-finished session)
                s_Error = "ArSession_create failed (" + std::to_string(created) + ")";
                s_State = "Unavailable";
                s_Requested = false;
                return false;
            }
            ArConfig* config = nullptr;
            s_Api.ArConfig_create(s_Session, &config);
            s_Api.ArConfig_setPlaneFindingMode(s_Session, config, AR_PLANE_FINDING_MODE_HORIZONTAL_AND_VERTICAL);
            s_Api.ArConfig_setLightEstimationMode(s_Session, config, AR_LIGHT_ESTIMATION_MODE_AMBIENT_INTENSITY);
            // The focus mode stays the one ARCore chose for this phone: "For optimal AR tracking performance, use the focus mode provided by the default
            // session config" (arcore_c_api.h). A lens that focuses while the phone moves changes the picture's scale, the tracking lost its points then
            const ArStatus configured = s_Api.ArSession_configure(s_Session, config);
            s_Api.ArConfig_destroy(config);
            if (configured != AR_SUCCESS)
            {
                s_Error = "ArSession_configure failed (" + std::to_string(configured) + ")";
                return false;
            }
            if (!CreateGpuObjects())
            {
                s_Error = "camera shader failed";
                return false;
            }
            s_Api.ArSession_setCameraTextureName(s_Session, s_CameraTexture);
            s_Api.ArFrame_create(s_Session, &s_Frame);
            const float identity[7] = { 0, 0, 0, 1, 0, 0, 0 };
            s_Api.ArPose_create(s_Session, identity, &s_Pose);
            s_Api.ArLightEstimate_create(s_Session, &s_LightEstimate);
            s_FrameTime = s_PointsTime = 0;
            const ArStatus resumed = s_Api.ArSession_resume(s_Session);
            if (resumed != AR_SUCCESS)
            {
                s_Error = "ArSession_resume failed (" + std::to_string(resumed) + ")";
                return false;
            }
            s_Running = true;
            s_State = "Initializing";
            s_Error.clear();
            CQ_CORE_INFO("[ARCore] Session running");
            return true;
        }

        void ReadPose(const float raw[7], glm::vec3& position, glm::quat& rotation)
        {
            rotation = glm::quat(raw[3], raw[0], raw[1], raw[2]);
            position = glm::vec3(raw[4], raw[5], raw[6]);
        }

        // Runs a function with every plane the session knows
        template<typename Function>
        void ForEachPlane(Function&& function)
        {
            ArTrackableList* list = nullptr;
            s_Api.ArTrackableList_create(s_Session, &list);
            s_Api.ArSession_getAllTrackables(s_Session, AR_TRACKABLE_PLANE, list);
            int32_t count = 0;
            s_Api.ArTrackableList_getSize(s_Session, list, &count);
            for (int32_t i = 0; i < count; ++i)
            {
                ArTrackable* t = nullptr;
                s_Api.ArTrackableList_acquireItem(s_Session, list, i, &t);
                if (!t)
                    continue;
                function(t);
                s_Api.ArTrackable_release(t);
            }
            s_Api.ArTrackableList_destroy(list);
        }

        void UpdatePlanes()
        {
            s_Planes.clear();
            ForEachPlane([](ArTrackable* t)
            {
                int32_t state = -1;
                s_Api.ArTrackable_getTrackingState(s_Session, t, &state);
                ArTrackable* subsumedBy = nullptr;
                s_Api.ArPlane_acquireSubsumedBy(s_Session, t, &subsumedBy);
                if (subsumedBy)
                    s_Api.ArTrackable_release(subsumedBy);
                if (state == AR_TRACKING_STATE_TRACKING && !subsumedBy)
                {
                    Plane p;
                    p.Id = reinterpret_cast<uintptr_t>(t);   // ARCore gives the same handle for the same trackable
                    float raw[7];
                    s_Api.ArPlane_getCenterPose(s_Session, t, s_Pose);
                    s_Api.ArPose_getPoseRaw(s_Session, s_Pose, raw);
                    ReadPose(raw, p.Position, p.Rotation);
                    s_Api.ArPlane_getExtentX(s_Session, t, &p.ExtentX);
                    s_Api.ArPlane_getExtentZ(s_Session, t, &p.ExtentZ);
                    s_Api.ArPlane_getType(s_Session, t, &p.Type);
                    int32_t n = 0;
                    s_Api.ArPlane_getPolygonSize(s_Session, t, &n);
                    std::vector<float> xz((size_t)std::max(n, 0));
                    if (n > 0)
                        s_Api.ArPlane_getPolygon(s_Session, t, xz.data());
                    for (int32_t k = 0; k + 1 < n; k += 2)
                        p.Polygon.emplace_back(xz[(size_t)k], xz[(size_t)k + 1]);
                    s_Planes.push_back(std::move(p));
                }
            });
        }

        // The points the device follows: they tell a bed from the floor before the floor itself is found
        void UpdatePoints()
        {
            ArPointCloud* cloud = nullptr;
            if (s_Api.ArFrame_acquirePointCloud(s_Session, s_Frame, &cloud) != AR_SUCCESS || !cloud)
                return;
            int64_t time = 0;
            s_Api.ArPointCloud_getTimestamp(s_Session, cloud, &time);
            int32_t count = 0;
            s_Api.ArPointCloud_getNumberOfPoints(s_Session, cloud, &count);
            if (count > 0 && time != s_PointsTime)
            {
                const float* data = nullptr;
                const int32_t* ids = nullptr;
                s_Api.ArPointCloud_getData(s_Session, cloud, &data);
                s_Api.ArPointCloud_getPointIds(s_Session, cloud, &ids);
                if (data)
                    s_Surfaces.AddPoints(data, ids, count, s_CamPos);
                s_PointsTime = time;
            }
            s_Api.ArPointCloud_release(cloud);
        }

        // The camera picture (its Y plane) and the pose of the camera itself: which part of it is the floor?
        bool s_PictureSeen = false;
        void UpdatePicture(const ArCamera* camera, bool tracking)
        {
            float raw[7];
            glm::vec3 position(0.0f);
            glm::quat rotation(1.0f, 0.0f, 0.0f, 0.0f);
            s_Api.ArCamera_getPose(s_Session, camera, s_Pose);
            s_Api.ArPose_getPoseRaw(s_Session, s_Pose, raw);
            ReadPose(raw, position, rotation);
            const glm::mat3 orientation = glm::mat3_cast(rotation);
            const auto take = [&](double time) {
                GreyPicture picture;
                ArImage* image = nullptr;
                if (s_Api.ArFrame_acquireCameraImage(s_Session, s_Frame, &image) != AR_SUCCESS || !image)
                    return picture;
                int32_t width = 0, height = 0, row = 0, pixel = 0, length = 0;
                const uint8_t* data = nullptr;
                s_Api.ArImage_getWidth(s_Session, image, &width);
                s_Api.ArImage_getHeight(s_Session, image, &height);
                s_Api.ArImage_getPlaneRowStride(s_Session, image, 0, &row);
                s_Api.ArImage_getPlanePixelStride(s_Session, image, 0, &pixel);
                s_Api.ArImage_getPlaneData(s_Session, image, 0, &data, &length);
                glm::vec2 focal(0.0f), center(0.0f);
                ArCameraIntrinsics* intrinsics = nullptr;
                s_Api.ArCameraIntrinsics_create(s_Session, &intrinsics);
                s_Api.ArCamera_getImageIntrinsics(s_Session, camera, intrinsics);
                s_Api.ArCameraIntrinsics_getFocalLength(s_Session, intrinsics, &focal.x, &focal.y);
                s_Api.ArCameraIntrinsics_getPrincipalPoint(s_Session, intrinsics, &center.x, &center.y);
                s_Api.ArCameraIntrinsics_destroy(intrinsics);
                if (data && width >= 160 && height >= 120 && pixel >= 1 && row >= width * pixel && focal.x > 1.0f && focal.y > 1.0f &&
                    (int64_t)length >= (int64_t)row * (height - 1) + (int64_t)(width - 1) * pixel + 1)
                    picture = ShrinkPicture(data, width, height, row, pixel, focal, center, position, orientation, time);
                s_Api.ArImage_release(image);
                if (!s_PictureSeen)
                    CQ_CORE_INFO("AR: camera pictures of {0} x {1} pixels (row {2}, pixel {3} bytes), focal length {4:.1f} / {5:.1f}, centre {6:.1f} / {7:.1f}{8}", width, height, row,
                                 pixel, focal.x, focal.y, center.x, center.y, picture.Pixels.empty() ? ": not usable for the floor search" : "");
                s_PictureSeen = true;
                return picture;
            };
            if (tracking)
                AddPicture(position, orientation, take);
            else if (!s_PictureSeen)
                take(0.0);
        }

        LightEstimate ReadLight()
        {
            LightEstimate light;
            if (!s_LightEstimate)
                return light;
            s_Api.ArFrame_getLightEstimate(s_Session, s_Frame, s_LightEstimate);
            int32_t state = 0;
            s_Api.ArLightEstimate_getState(s_Session, s_LightEstimate, &state);
            if (state != AR_LIGHT_ESTIMATE_STATE_VALID)
                return light;
            float correction[4] = { 1.0f, 1.0f, 1.0f, 0.466f };
            s_Api.ArLightEstimate_getColorCorrection(s_Session, s_LightEstimate, correction);
            // Gamma values, middle grey is 0.466 (arcore_c_api.h ArLightEstimate_getPixelIntensity)
            light.Valid = correction[3] > 0.0f;
            light.Intensity = std::pow(std::max(correction[3], 0.0f), 2.2f) / 0.18f;
            for (int i = 0; i < 3; ++i)
                light.Color[i] = std::pow(std::max(correction[i], 0.0f), 2.2f);
            return light;
        }

        // The camera image -> RGBA8 at the screen size (the display rotation and the crop with
        // ARCore's transform)
        void CopyCameraImage(int w, int h)
        {
            const float ndc[8] = { -1, -1, 1, -1, -1, 1, 1, 1 };
            float uv[8];
            s_Api.ArFrame_transformCoordinates2d(s_Session, s_Frame, AR_COORDINATES_2D_OPENGL_NORMALIZED_DEVICE_COORDINATES, 4, ndc,
                                                 AR_COORDINATES_2D_TEXTURE_NORMALIZED, uv);
            EnsureColorTarget(w, h);
            GLint prevFbo = 0, prevViewport[4], prevProgram = 0, prevVao = 0;
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo);
            glGetIntegerv(GL_VIEWPORT, prevViewport);
            glGetIntegerv(GL_CURRENT_PROGRAM, &prevProgram);
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prevVao);
            const GLboolean depth = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE),
                            scissor = glIsEnabled(GL_SCISSOR_TEST);
            glBindFramebuffer(GL_FRAMEBUFFER, s_Fbo);
            glViewport(0, 0, w, h);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glDisable(GL_CULL_FACE);
            glDisable(GL_SCISSOR_TEST);
            glUseProgram(s_Program);
            glUniform2fv(s_UVLocation, 4, uv);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(kTextureExternalOES, s_CameraTexture);
            glUniform1i(glGetUniformLocation(s_Program, "u_Camera"), 0);
            glBindVertexArray(s_Vao);
            glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            glBindTexture(kTextureExternalOES, 0);
            glBindVertexArray((GLuint)prevVao);
            glUseProgram((GLuint)prevProgram);
            glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
            glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
            if (depth) glEnable(GL_DEPTH_TEST);
            if (blend) glEnable(GL_BLEND);
            if (cull) glEnable(GL_CULL_FACE);
            if (scissor) glEnable(GL_SCISSOR_TEST);
            s_HasImage = true;
        }
    }

    bool Start()
    {
        Stop();
        s_Requested = true;
        s_State = "Initializing";
        s_Error.clear();
        if (!LoadLibrary())
        {
            s_State = "Unavailable";
            CQ_CORE_WARN("[ARCore] {0}", s_Error);
            s_Requested = false;
            return false;
        }
        s_NextTry = std::chrono::steady_clock::now();
        return true;   // the session is set up in Update (availability / permission / installation may take a few frames)
    }

    void Stop()
    {
        if (s_Session)
        {
            for (const auto& [id, anchor] : s_Anchors)
                s_Api.ArAnchor_release(anchor);
            s_Anchors.clear();
            s_Api.ArSession_pause(s_Session);
            if (s_LightEstimate) s_Api.ArLightEstimate_destroy(s_LightEstimate);
            if (s_Pose) s_Api.ArPose_destroy(s_Pose);
            if (s_Frame) s_Api.ArFrame_destroy(s_Frame);
            s_Api.ArSession_destroy(s_Session);
        }
        s_Session = nullptr;
        s_Frame = nullptr;
        s_Pose = nullptr;
        s_LightEstimate = nullptr;
        s_Running = false;
        s_Requested = false;
        s_HasImage = false;
        s_CamValid = false;
        ForgetRoom();
        s_Rotation = -1;
        s_State = "Unavailable";
    }

    void Update()
    {
        if (!s_Requested)
            return;
        if (!s_Running)
        {
            const auto now = std::chrono::steady_clock::now();
            if (now < s_NextTry)
                return;
            s_NextTry = now + std::chrono::milliseconds(500);
            if (!TryCreateSession())
            {
                if (!s_Error.empty())
                    CQ_CORE_WARN("[ARCore] {0}", s_Error);
                if (s_Session && !s_Running)
                {
                    s_Api.ArSession_destroy(s_Session);
                    s_Session = nullptr;
                }
                return;
            }
        }
        // Tell ARCore if the display size / rotation changed
        int w = 0, h = 0;
        glfwGetFramebufferSize(static_cast<GLFWwindow*>(Application::Get().GetWindow().GetNativeWindow()), &w, &h);
        if (w <= 0 || h <= 0)
            return;
        JNIEnv* env = Env();
        const int rotation = env ? DisplayRotation(env) : 0;
        if (w != s_DisplayW || h != s_DisplayH || rotation != s_Rotation)
        {
            s_DisplayW = w;
            s_DisplayH = h;
            s_Rotation = rotation;
            s_Api.ArSession_setDisplayGeometry(s_Session, rotation, w, h);
        }
        const ArStatus st = s_Api.ArSession_update(s_Session, s_Frame);
        if (st == AR_ERROR_SESSION_PAUSED)
        {
            s_Api.ArSession_resume(s_Session);
            return;
        }
        if (st != AR_SUCCESS)
            return;
        // The camera gives fewer pictures than the screen shows frames at times (in a dark room it exposes longer): the same one again changes nothing
        int64_t time = 0;
        s_Api.ArFrame_getTimestamp(s_Session, s_Frame, &time);
        if (time == s_FrameTime && time != 0 && s_HasImage)
            return;
        s_FrameTime = time;
        ++s_Frames;
        CopyCameraImage(w, h);
        ArCamera* camera = nullptr;
        s_Api.ArFrame_acquireCamera(s_Session, s_Frame, &camera);
        int32_t tracking = -1;
        s_Api.ArCamera_getTrackingState(s_Session, camera, &tracking);
        if (tracking == AR_TRACKING_STATE_TRACKING)
        {
            float raw[7];
            s_Api.ArCamera_getDisplayOrientedPose(s_Session, camera, s_Pose);
            s_Api.ArPose_getPoseRaw(s_Session, s_Pose, raw);
            ReadPose(raw, s_CamPos, s_CamRot);
            s_CamValid = true;
            float proj[16];
            s_Api.ArCamera_getProjectionMatrix(s_Session, camera, 0.05f, 100.0f, proj);
            if (std::abs(proj[5]) > 1e-4f)
                s_FovY = glm::degrees(2.0f * std::atan(1.0f / proj[5]));
            s_State = "Tracking";
            s_Failure.clear();
        }
        else
        {
            s_State = tracking == AR_TRACKING_STATE_PAUSED ? (s_CamValid ? "Limited" : "Initializing") : "Limited";
            int32_t reason = 0;
            s_Api.ArCamera_getTrackingFailureReason(s_Session, camera, &reason);
            static const char* const kReasons[] = { "", "BadState", "InsufficientLight", "ExcessiveMotion", "InsufficientFeatures", "CameraUnavailable" };
            s_Failure = reason >= 0 && reason < 6 ? kReasons[reason] : "";
        }
        if (tracking == AR_TRACKING_STATE_TRACKING)   // otherwise the planes of the last good frame stay
        {
            UpdatePlanes();
            UpdatePoints();
            UpdatePicture(camera, true);
            AfterUpdate(s_CamPos, ReadLight());
        }
        else
            UpdatePicture(camera, false);
        s_Api.ArCamera_release(camera);
    }

    uint64_t CreateAnchor(const glm::vec3& position, const glm::quat& rotation)
    {
        if (!s_Running || s_State != "Tracking")
            return 0;
        const float raw[7] = { rotation.x, rotation.y, rotation.z, rotation.w, position.x, position.y, position.z };
        ArPose* pose = nullptr;
        s_Api.ArPose_create(s_Session, raw, &pose);
        // On a plane if there is one under it: the anchor then follows what the device learns about that plane
        uint64_t under = 0;
        for (const Plane& plane : s_Planes)
            if (plane.Type == 0 && std::abs(plane.Position.y - position.y) < 0.1f && InsidePlane(plane, position.x, position.z))
                under = plane.Id;
        ArAnchor* anchor = nullptr;
        if (under)
            ForEachPlane([&](ArTrackable* t)
            {
                if (!anchor && reinterpret_cast<uintptr_t>(t) == under && s_Api.ArTrackable_acquireNewAnchor(s_Session, t, pose, &anchor) != AR_SUCCESS)
                    anchor = nullptr;
            });
        if (!anchor && s_Api.ArSession_acquireNewAnchor(s_Session, pose, &anchor) != AR_SUCCESS)
            anchor = nullptr;
        s_Api.ArPose_destroy(pose);
        if (!anchor)
            return 0;
        s_Anchors[s_NextAnchor] = anchor;
        return s_NextAnchor++;
    }

    AnchorState AnchorPose(uint64_t anchor, glm::vec3& position, glm::quat& rotation)
    {
        const auto it = s_Anchors.find(anchor);
        if (!s_Running || it == s_Anchors.end())
            return AnchorState::None;
        int32_t state = AR_TRACKING_STATE_STOPPED;
        s_Api.ArAnchor_getTrackingState(s_Session, it->second, &state);
        if (state == AR_TRACKING_STATE_STOPPED)
            return AnchorState::None;
        float raw[7];
        s_Api.ArAnchor_getPose(s_Session, it->second, s_Pose);
        s_Api.ArPose_getPoseRaw(s_Session, s_Pose, raw);
        ReadPose(raw, position, rotation);
        return state == AR_TRACKING_STATE_TRACKING ? AnchorState::Tracking : AnchorState::Paused;
    }

    void RemoveAnchor(uint64_t anchor)
    {
        const auto it = s_Anchors.find(anchor);
        if (it == s_Anchors.end())
            return;
        s_Api.ArAnchor_detach(s_Session, it->second);
        s_Api.ArAnchor_release(it->second);
        s_Anchors.erase(it);
    }

    bool IsRunning() { return s_Running; }

    bool CameraPose(glm::vec3& position, glm::quat& rotation)
    {
        if (!s_CamValid)
            return false;
        position = s_CamPos;
        rotation = s_CamRot;
        return true;
    }

    float CameraFovY() { return s_CamValid ? s_FovY : 0.0f; }

    bool Raycast(float pixelX, float pixelY, HitResult& out)
    {
        if (!s_Running || !s_Frame)
            return false;
        ArHitResultList* list = nullptr;
        s_Api.ArHitResultList_create(s_Session, &list);
        s_Api.ArFrame_hitTest(s_Session, s_Frame, pixelX, pixelY, list);
        int32_t count = 0;
        s_Api.ArHitResultList_getSize(s_Session, list, &count);
        bool found = false;
        ArHitResult* hit = nullptr;
        s_Api.ArHitResult_create(s_Session, &hit);
        for (int32_t i = 0; i < count && !found; ++i)
        {
            s_Api.ArHitResultList_getItem(s_Session, list, i, hit);
            ArTrackable* t = nullptr;
            s_Api.ArHitResult_acquireTrackable(s_Session, hit, &t);
            if (!t)
                continue;
            int32_t type = 0;
            s_Api.ArTrackable_getType(s_Session, t, &type);
            if (type == AR_TRACKABLE_PLANE)
            {
                s_Api.ArHitResult_getHitPose(s_Session, hit, s_Pose);
                int32_t inside = 0;
                s_Api.ArPlane_isPoseInPolygon(s_Session, t, s_Pose, &inside);
                if (inside)
                {
                    float raw[7];
                    s_Api.ArPose_getPoseRaw(s_Session, s_Pose, raw);
                    glm::quat q;
                    ReadPose(raw, out.Point, q);
                    out.Normal = q * glm::vec3(0.0f, 1.0f, 0.0f);
                    out.PlaneId = reinterpret_cast<uintptr_t>(t);
                    out.Distance = s_CamValid ? glm::distance(out.Point, s_CamPos) : 0.0f;
                    found = true;
                }
            }
            s_Api.ArTrackable_release(t);
        }
        s_Api.ArHitResult_destroy(hit);
        s_Api.ArHitResultList_destroy(list);
        return found;
    }

    uint32_t BackgroundTexture() { return s_Running && s_HasImage ? s_ColorTexture : 0; }
    uint64_t FramesUpdated() { return s_Frames; }
#endif
}
