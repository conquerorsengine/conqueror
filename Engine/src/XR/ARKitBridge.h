#pragma once

#include "XR/ARCore.h"

#include <functional>
#include <string>
#include <vector>

// iOS / iPadOS: the Apple ARKit back end of the ARCore API (XR/ARCore.h) (Platform/iOS/ARKitSession.mm). Scripts and the scene use the
// same AR functions (ARCameraPose, ARPlanes, ARRaycast, the camera image in the background); like Unity AR Foundation's ARKit provider.
// Exists only in the iOS build
namespace Conqueror::ARKitBridge
{
    // World tracking + horizontal / vertical plane detection session. False if the device does not support it (state
    // "Unavailable", error the reason)
    bool Start(std::string& state, std::string& error);
    void Stop();
    // Every frame (main thread, GL context): the pose, field of view, planes and camera image if there is a new ARKit
    // frame
    struct Room
    {
        std::vector<glm::vec4> Points;       // feature points in world space, w = 1
        std::vector<int32_t> Ids;
        ARCore::LightEstimate Light;
    };
    void Update(std::string& state, std::string& error, std::string& failure, std::vector<ARCore::Plane>& planes, Room& room);
    // The current camera picture (its Y plane, only valid during the call) with the camera's own pose; nothing is called without one
    struct Frame
    {
        const uint8_t* Pixels = nullptr;
        int Width = 0, Height = 0, RowBytes = 0;
        glm::vec2 Focal{ 0.0f }, Center{ 0.0f };   // pixels
        glm::vec3 Position{ 0.0f };
        glm::mat3 Orientation{ 1.0f };             // x right, y up in the picture, looking along -z
    };
    void CameraFrame(const std::function<void(const Frame&)>& use);
    uint64_t CreateAnchor(const glm::vec3& position, const glm::quat& rotation);
    ARCore::AnchorState AnchorPose(uint64_t anchor, glm::vec3& position, glm::quat& rotation);
    void RemoveAnchor(uint64_t anchor);
    bool IsRunning();
    bool CameraPose(glm::vec3& position, glm::quat& rotation);
    float CameraFovY();
    bool Raycast(float pixelX, float pixelY, ARCore::HitResult& out);
    uint32_t BackgroundTexture();
    uint64_t FramesUpdated();
}
