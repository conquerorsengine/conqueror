// The iOS / iPadOS back end of the ARCore API (XR/ARCore.h): Apple ARKit (256). The same AR functions as Unity AR Foundation's ARKit
// provider and Unreal's Apple ARKit plug-in: world tracking, horizontal / vertical plane detection, hit testing, the device camera's
// pose and field of view, the camera image as the scene's background. On Metal the engine calls GL through the MtlGL translation
// layer: the camera image is converted on the CPU (YCbCr 4:2:0 full range, BT.601 -> RGB), rotated and cropped with ARKit's display
// transform and written into a GL texture (at the screen's aspect ratio, as with ARCore). Built only in the iOS build
// (Platform/iOS/*.mm)
#include "XR/ARKitBridge.h"

#include "Core/Logging/Log.h"
#include "Platform/iOS/iOSPlatform.h"
#include "Platform/iOS/ARKitImage.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#import <ARKit/ARKit.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreVideo/CoreVideo.h>
#import <UIKit/UIKit.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Conqueror::ARKitBridge
{
    namespace
    {
        ARSession* s_Session = nil;
        bool s_Running = false;
        double s_LastTimestamp = -1.0;
        uint64_t s_Frames = 0;
        bool s_CamValid = false;
        glm::vec3 s_CamPos{ 0.0f };
        glm::quat s_CamRot{ 1.0f, 0.0f, 0.0f, 0.0f };
        float s_FovY = 0.0f;
        GLuint s_Texture = 0;
        int s_TexW = 0, s_TexH = 0;
        bool s_HasImage = false;
        std::vector<uint8_t> s_Rgba;
        NSMutableDictionary<NSNumber*, ARAnchor*>* s_Anchors = nil;   // the number the engine knows -> the anchor as it was added
        uint64_t s_NextAnchor = 1;

        glm::mat4 ToGlm(const simd_float4x4& m)
        {
            glm::mat4 r(1.0f);
            for (int c = 0; c < 4; ++c)
                r[c] = glm::vec4(m.columns[c][0], m.columns[c][1], m.columns[c][2], m.columns[c][3]);
            return r;
        }

        uint64_t IdOf(NSUUID* uuid)
        {
            uuid_t bytes;
            [uuid getUUIDBytes:bytes];
            uint64_t id = 0;
            std::memcpy(&id, bytes, sizeof(id));
            return id ? id : 1;
        }

        UIInterfaceOrientation Orientation()
        {
            if (@available(iOS 13.0, *))
            {
                for (UIScene* scene in [UIApplication sharedApplication].connectedScenes)
                    if ([scene isKindOfClass:[UIWindowScene class]])
                        return ((UIWindowScene*)scene).interfaceOrientation;
            }
            return UIInterfaceOrientationPortrait;
        }

        // The screen's size in points (by orientation) and the pixel scale
        CGSize ViewportPoints()
        {
            return [UIScreen mainScreen].bounds.size;
        }

        // Camera image -> RGBA8 (the longest side of the screen size at most 1280 pixels), rotated and cropped with ARKit's
        // display transform; since a GL texture starts at the bottom the rows are written in reverse order
        void CopyCameraImage(ARFrame* frame, UIInterfaceOrientation orientation, CGSize viewport)
        {
            CVPixelBufferRef pb = frame.capturedImage;
            if (!pb || CVPixelBufferGetPlaneCount(pb) < 2 || viewport.width <= 0.0 || viewport.height <= 0.0)
                return;
            const float scale = std::max(1.0f, Conqueror::iOS::ContentScale());
            float w = (float)viewport.width * scale, h = (float)viewport.height * scale;
            const float shrink = std::min(1.0f, 1280.0f / std::max(w, h));
            const int W = std::max(1, (int)std::lround(w * shrink)), H = std::max(1, (int)std::lround(h * shrink));
            // A normalised point of the view -> a normalised point of the image (both with a top-left origin)
            const CGAffineTransform toImage = CGAffineTransformInvert([frame displayTransformForOrientation:orientation viewportSize:viewport]);

            CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
            const int yw = (int)CVPixelBufferGetWidthOfPlane(pb, 0), yh = (int)CVPixelBufferGetHeightOfPlane(pb, 0);
            const int cw = (int)CVPixelBufferGetWidthOfPlane(pb, 1), ch = (int)CVPixelBufferGetHeightOfPlane(pb, 1);
            const uint8_t* yPlane = (const uint8_t*)CVPixelBufferGetBaseAddressOfPlane(pb, 0);
            const uint8_t* cPlane = (const uint8_t*)CVPixelBufferGetBaseAddressOfPlane(pb, 1);
            const size_t yStride = CVPixelBufferGetBytesPerRowOfPlane(pb, 0), cStride = CVPixelBufferGetBytesPerRowOfPlane(pb, 1);
            if (!yPlane || !cPlane || yw <= 0 || yh <= 0 || cw <= 0 || ch <= 0)
            {
                CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
                return;
            }
            s_Rgba.resize((size_t)W * (size_t)H * 4);
            uint8_t* out = s_Rgba.data();
            ARKitImage::Planes planes;
            planes.Y = yPlane;
            planes.YWidth = yw;
            planes.YHeight = yh;
            planes.YStride = yStride;
            planes.CbCr = cPlane;
            planes.CWidth = cw;
            planes.CHeight = ch;
            planes.CStride = cStride;
            const ARKitImage::Affine t{ toImage.a, toImage.b, toImage.c, toImage.d, toImage.tx, toImage.ty };
            dispatch_apply((size_t)H, dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0), ^(size_t row) {
                ARKitImage::ConvertRow(planes, t, W, H, (int)row, out);
            });
            CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);

            GLint prevTexture = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTexture);
            if (!s_Texture)
                glGenTextures(1, &s_Texture);
            glBindTexture(GL_TEXTURE_2D, s_Texture);
            if (W != s_TexW || H != s_TexH)
            {
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                s_TexW = W;
                s_TexH = H;
            }
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, s_Rgba.data());
            glBindTexture(GL_TEXTURE_2D, (GLuint)prevTexture);
            s_HasImage = true;
        }

        void ReadPlanes(ARFrame* frame, std::vector<ARCore::Plane>& planes)
        {
            planes.clear();
            for (ARAnchor* anchor in frame.anchors)
            {
                if (![anchor isKindOfClass:[ARPlaneAnchor class]])
                    continue;
                ARPlaneAnchor* pa = (ARPlaneAnchor*)anchor;
                ARCore::Plane p;
                p.Id = IdOf(pa.identifier);
                // The anchor's local +Y axis is the plane's normal (like the centre pose in ARCore); the centre is in
                // the anchor's local space
                const glm::mat4 m = ToGlm(pa.transform);
                const simd_float3 center = pa.center;
                p.Position = glm::vec3(m * glm::vec4(center.x, center.y, center.z, 1.0f));
                p.Rotation = glm::normalize(glm::quat_cast(glm::mat3(m)));
                if (@available(iOS 16.0, *))
                {
                    p.ExtentX = pa.planeExtent.width;
                    p.ExtentZ = pa.planeExtent.height;
                }
                else
                {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
                    p.ExtentX = pa.extent.x;
                    p.ExtentZ = pa.extent.z;
#pragma clang diagnostic pop
                }
                p.Type = 0;
                if (pa.alignment == ARPlaneAnchorAlignmentVertical)
                    p.Type = 2;
                else if (ARPlaneAnchor.classificationSupported && pa.classification == ARPlaneClassificationCeiling)
                    p.Type = 1;
                if (ARPlaneAnchor.classificationSupported)
                    switch (pa.classification)
                    {
                        case ARPlaneClassificationFloor: p.Hint = ARCore::SurfaceLabel::Floor; break;
                        case ARPlaneClassificationTable:
                        case ARPlaneClassificationSeat: p.Hint = ARCore::SurfaceLabel::Raised; break;
                        default: break;
                    }
                // Boundary: the anchor's local XZ, relative to the centre (like ARCore's polygon)
                ARPlaneGeometry* geo = pa.geometry;
                for (NSUInteger i = 0; geo && i < geo.boundaryVertexCount; ++i)
                {
                    const simd_float3 v = geo.boundaryVertices[i];
                    p.Polygon.emplace_back(v.x - center.x, v.z - center.z);
                }
                planes.push_back(std::move(p));
            }
        }
    }

    namespace
    {
        // The colour of a light of this temperature, linear, green = 1 (Tanner Helland's fit of the black body colours)
        glm::vec3 ColorOfTemperature(float kelvin)
        {
            const float t = std::clamp(kelvin, 1500.0f, 15000.0f) / 100.0f;
            const float r = t <= 66.0f ? 255.0f : 329.698727f * std::pow(t - 60.0f, -0.1332047592f);
            const float g = t <= 66.0f ? 99.4708025861f * std::log(t) - 161.1195681661f : 288.1221695283f * std::pow(t - 60.0f, -0.0755148492f);
            const float b = t >= 66.0f ? 255.0f : t <= 19.0f ? 0.0f : 138.5177312231f * std::log(t - 10.0f) - 305.0447927307f;
            const auto linear = [](float v) { return std::pow(std::clamp(v, 0.0f, 255.0f) / 255.0f, 2.2f); };
            const glm::vec3 c(linear(r), linear(g), linear(b));
            return c / std::max(c.y, 1e-3f);
        }

        void ReadRoom(ARFrame* frame, Room& room)
        {
            // The points the device follows: they tell a bed from the floor before the floor itself is found
            if (ARPointCloud* cloud = frame.rawFeaturePoints)
                for (NSUInteger i = 0; i < cloud.count; ++i)
                {
                    const vector_float3 p = cloud.points[i];
                    room.Points.emplace_back(p.x, p.y, p.z, 1.0f);
                    room.Ids.push_back((int32_t)cloud.identifiers[i]);
                }
            if (ARLightEstimate* light = frame.lightEstimate)
            {
                // 1000 lumen: a normally lit room; the white point against 6500 K
                room.Light.Valid = light.ambientIntensity > 0.0;
                room.Light.Intensity = (float)light.ambientIntensity / 1000.0f;
                room.Light.Color = ColorOfTemperature((float)light.ambientColorTemperature) / ColorOfTemperature(6500.0f);
            }
        }
    }

    bool Start(std::string& state, std::string& error)
    {
        Stop();
        if (![ARWorldTrackingConfiguration isSupported])
        {
            state = "Unavailable";
            error = "This device does not support ARKit world tracking (iPhone 6s / iPad 5th generation or newer, A9 chip)";
            return false;
        }
        const AVAuthorizationStatus camera = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
        if (camera == AVAuthorizationStatusDenied || camera == AVAuthorizationStatusRestricted)
        {
            state = "Unavailable";
            error = "Camera access is denied (Settings > Privacy & Security > Camera)";
            return false;
        }
        ARWorldTrackingConfiguration* config = [ARWorldTrackingConfiguration new];
        config.planeDetection = ARPlaneDetectionHorizontal | ARPlaneDetectionVertical;
        config.lightEstimationEnabled = YES;
        s_Session = [ARSession new];
        // The camera permission is asked by iOS on the first launch (Info.plist
        // NSCameraUsageDescription)
        [s_Session runWithConfiguration:config];
        s_Running = true;
        s_LastTimestamp = -1.0;
        state = camera == AVAuthorizationStatusNotDetermined ? "Waiting for camera permission" : "Initializing";
        error.clear();
        CQ_CORE_INFO("[ARKit] world tracking session started");
        return true;
    }

    void Stop()
    {
        if (s_Session)
            [s_Session pause];
        s_Session = nil;
        s_Anchors = nil;
        s_Running = false;
        s_CamValid = false;
        s_HasImage = false;
        if (s_Texture)
        {
            glDeleteTextures(1, &s_Texture);
            s_Texture = 0;
            s_TexW = s_TexH = 0;
        }
    }

    void Update(std::string& state, std::string& error, std::string& failure, std::vector<ARCore::Plane>& planes, Room& room)
    {
        if (!s_Running || !s_Session)
            return;
        @autoreleasepool
        {
            ARFrame* frame = s_Session.currentFrame;
            if (!frame)
            {
                if ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo] == AVAuthorizationStatusDenied)
                {
                    state = "Unavailable";
                    error = "Camera access is denied (Settings > Privacy & Security > Camera)";
                }
                return;
            }
            if (frame.timestamp == s_LastTimestamp)
                return;
            s_LastTimestamp = frame.timestamp;
            ++s_Frames;

            ARCamera* camera = frame.camera;
            switch (camera.trackingState)
            {
                case ARTrackingStateNormal: state = "Tracking"; break;
                case ARTrackingStateLimited: state = "Limited"; break;
                default: state = "Initializing"; break;
            }
            failure.clear();
            if (camera.trackingState == ARTrackingStateLimited)
                switch (camera.trackingStateReason)
                {
                    case ARTrackingStateReasonExcessiveMotion: failure = "ExcessiveMotion"; break;
                    case ARTrackingStateReasonInsufficientFeatures: failure = "InsufficientFeatures"; break;
                    case ARTrackingStateReasonRelocalizing: failure = "Relocalizing"; break;
                    case ARTrackingStateReasonInitializing: state = "Initializing"; break;
                    default: break;
                }
            const UIInterfaceOrientation orientation = Orientation();
            const CGSize viewport = ViewportPoints();
            s_CamValid = camera.trackingState != ARTrackingStateNotAvailable;
            if (s_CamValid)
            {
                // The inverse of the view matrix in the screen orientation: the camera's world transform (ARKit: right-handed, +Y
                // up, the camera looks at -Z)
                const glm::mat4 world = glm::inverse(ToGlm([camera viewMatrixForOrientation:orientation]));
                s_CamPos = glm::vec3(world[3]);
                s_CamRot = glm::normalize(glm::quat_cast(glm::mat3(world)));
                const simd_float4x4 proj = [camera projectionMatrixForOrientation:orientation viewportSize:viewport zNear:0.05 zFar:1000.0];
                const float f = proj.columns[1][1];
                s_FovY = f > 0.0f ? glm::degrees(2.0f * std::atan(1.0f / f)) : 0.0f;
            }
            ReadPlanes(frame, planes);
            ReadRoom(frame, room);
            CopyCameraImage(frame, orientation, viewport);
        }
    }

    bool IsRunning() { return s_Running; }

    bool CameraPose(glm::vec3& position, glm::quat& rotation)
    {
        if (!s_Running || !s_CamValid)
            return false;
        position = s_CamPos;
        rotation = s_CamRot;
        return true;
    }

    float CameraFovY() { return s_CamValid ? s_FovY : 0.0f; }

    void CameraFrame(const std::function<void(const Frame&)>& use)
    {
        ARFrame* frame = s_Session ? s_Session.currentFrame : nil;
        CVPixelBufferRef pb = frame ? frame.capturedImage : nullptr;
        if (!pb || CVPixelBufferGetPlaneCount(pb) < 1 || frame.camera.trackingState != ARTrackingStateNormal)
            return;
        CVPixelBufferLockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
        Frame out;
        out.Pixels = (const uint8_t*)CVPixelBufferGetBaseAddressOfPlane(pb, 0);
        out.Width = (int)CVPixelBufferGetWidthOfPlane(pb, 0);
        out.Height = (int)CVPixelBufferGetHeightOfPlane(pb, 0);
        out.RowBytes = (int)CVPixelBufferGetBytesPerRowOfPlane(pb, 0);
        // The matrix is for camera.imageResolution, the size of this picture
        const matrix_float3x3 k = frame.camera.intrinsics;
        out.Focal = { k.columns[0].x, k.columns[1].y };
        out.Center = { k.columns[2].x, k.columns[2].y };
        const matrix_float4x4 m = frame.camera.transform;
        for (int c = 0; c < 3; ++c)
            out.Orientation[c] = { m.columns[c].x, m.columns[c].y, m.columns[c].z };
        out.Position = { m.columns[3].x, m.columns[3].y, m.columns[3].z };
        if (out.Pixels && out.Width >= 160 && out.Height >= 120)
            use(out);
        CVPixelBufferUnlockBaseAddress(pb, kCVPixelBufferLock_ReadOnly);
    }

    uint64_t CreateAnchor(const glm::vec3& position, const glm::quat& rotation)
    {
        if (!s_Running || !s_Session || !s_CamValid)
            return 0;
        glm::mat4 m = glm::mat4_cast(rotation);
        m[3] = glm::vec4(position, 1.0f);
        simd_float4x4 t;
        for (int c = 0; c < 4; ++c)
            t.columns[c] = simd_make_float4(m[c][0], m[c][1], m[c][2], m[c][3]);
        ARAnchor* anchor = [[ARAnchor alloc] initWithTransform:t];
        [s_Session addAnchor:anchor];
        if (!s_Anchors)
            s_Anchors = [NSMutableDictionary new];
        s_Anchors[@(s_NextAnchor)] = anchor;
        return s_NextAnchor++;
    }

    ARCore::AnchorState AnchorPose(uint64_t anchor, glm::vec3& position, glm::quat& rotation)
    {
        ARAnchor* added = s_Anchors[@(anchor)];
        if (!s_Running || !added)
            return ARCore::AnchorState::None;
        @autoreleasepool
        {
            // The frame holds the corrected one (it arrives a frame or two after it was added)
            ARAnchor* now = added;
            for (ARAnchor* candidate in s_Session.currentFrame.anchors)
                if ([candidate.identifier isEqual:added.identifier])
                {
                    now = candidate;
                    break;
                }
            const glm::mat4 m = ToGlm(now.transform);
            position = glm::vec3(m[3]);
            rotation = glm::normalize(glm::quat_cast(glm::mat3(m)));
        }
        return s_Session.currentFrame.camera.trackingState == ARTrackingStateNormal ? ARCore::AnchorState::Tracking : ARCore::AnchorState::Paused;
    }

    void RemoveAnchor(uint64_t anchor)
    {
        if (ARAnchor* added = s_Anchors[@(anchor)])
        {
            [s_Session removeAnchor:added];
            [s_Anchors removeObjectForKey:@(anchor)];
        }
    }

    bool Raycast(float pixelX, float pixelY, ARCore::HitResult& out)
    {
        if (!s_Running || !s_Session)
            return false;
        @autoreleasepool
        {
            ARFrame* frame = s_Session.currentFrame;
            if (!frame)
                return false;
            const CGSize viewport = ViewportPoints();
            const float scale = std::max(1.0f, Conqueror::iOS::ContentScale());
            if (viewport.width <= 0.0 || viewport.height <= 0.0)
                return false;
            // Screen pixel (top-left origin) -> a normalised point of the view -> a normalised point of the image
            const CGPoint view = CGPointMake(pixelX / (viewport.width * scale), pixelY / (viewport.height * scale));
            const CGAffineTransform toImage = CGAffineTransformInvert([frame displayTransformForOrientation:Orientation() viewportSize:viewport]);
            const CGPoint image = CGPointApplyAffineTransform(view, toImage);
            ARRaycastResult* hit = nil;
            // First the detected plane itself (like ARCore's plane polygon test), otherwise the estimated
            // plane
            for (int pass = 0; pass < 2 && !hit; ++pass)
            {
                ARRaycastQuery* query = [frame raycastQueryFromPoint:image
                                                      allowingTarget:pass == 0 ? ARRaycastTargetExistingPlaneGeometry : ARRaycastTargetEstimatedPlane
                                                           alignment:ARRaycastTargetAlignmentAny];
                if (!query)
                    continue;
                NSArray<ARRaycastResult*>* results = [s_Session raycast:query];
                if (results.count > 0)
                    hit = results.firstObject;
            }
            if (!hit)
                return false;
            const glm::mat4 m = ToGlm(hit.worldTransform);
            out.Point = glm::vec3(m[3]);
            out.Normal = glm::normalize(glm::vec3(m[1]));
            out.PlaneId = hit.anchor ? IdOf(hit.anchor.identifier) : 0;
            out.Distance = s_CamValid ? glm::length(out.Point - s_CamPos) : 0.0f;
            return true;
        }
    }

    uint32_t BackgroundTexture() { return (s_Running && s_HasImage) ? s_Texture : 0; }
    uint64_t FramesUpdated() { return s_Frames; }
}
