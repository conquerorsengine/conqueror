#pragma once

#include "XR/ARCore.h"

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
    void Update(std::string& state, std::string& error, std::vector<ARCore::Plane>& planes);
    bool IsRunning();
    bool CameraPose(glm::vec3& position, glm::quat& rotation);
    float CameraFovY();
    bool Raycast(float pixelX, float pixelY, ARCore::HitResult& out);
    uint32_t BackgroundTexture();
    uint64_t FramesUpdated();
}
