#include "EditorCamera.h"
#include "Core/Input/Input.h"
#include "Core/KeyCodes.h"
#include "Core/MouseCodes.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

namespace Conqueror
{
    EditorCamera::EditorCamera(float fov, float aspectRatio, float nearClip, float farClip)
        : m_FOV(fov), m_AspectRatio(aspectRatio), m_NearClip(nearClip), m_FarClip(farClip)
    {
        UpdateView();
    }

    void EditorCamera::SetCameraMode(EditorCameraMode mode)
    {
        if (m_CameraMode == mode)
            return;

        m_CameraMode = mode;

        if (m_CameraMode == EditorCameraMode::Orthographic2D)
        {
            m_FocalPoint.z = 0.0f;
            m_Pitch = 0.0f;
            m_Yaw = 0.0f;
            if (m_Distance < 5.0f)
                m_Distance = 10.0f;
            m_OrthographicSize = glm::max(m_Distance * 0.5f, 5.0f);
        }
        else
        {
            m_Pitch = glm::radians(30.0f);
            m_Yaw = glm::radians(45.0f);
        }

        UpdateProjection();
        UpdateView();
    }

    void EditorCamera::UpdateProjection()
    {
        if (m_ViewportHeight > 0.0f)
            m_AspectRatio = m_ViewportWidth / m_ViewportHeight;
        else
            m_AspectRatio = 1.778f;

        if (m_CameraMode == EditorCameraMode::Orthographic2D)
        {
            const float halfHeight = m_OrthographicSize;
            const float halfWidth = halfHeight * m_AspectRatio;
            m_Projection = glm::ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, m_NearClip, m_FarClip);
            return;
        }

        // Dynamic clipping (Unity "Dynamic Clipping"): when far away the near plane grows with the distance; at a
        // fixed 0.1 m the depth resolution at 3000 m dropped to ~5 m and surfaces and the grid flickered
        const float nearClip = std::max(m_NearClip, m_Distance * 0.0005f);
        const float farClip = std::max(m_FarClip, m_Distance * 50.0f);
        m_Projection = glm::perspective(glm::radians(m_FOV), m_AspectRatio, nearClip, farClip);
    }

    void EditorCamera::UpdateView()
    {
        if (m_CameraMode == EditorCameraMode::Orthographic2D)
        {
            m_FocalPoint.z = 0.0f;
            m_Position = glm::vec3(m_FocalPoint.x, m_FocalPoint.y, m_Distance);
            m_ViewMatrix = glm::lookAt(m_Position, m_FocalPoint, glm::vec3(0.0f, 1.0f, 0.0f));
            return;
        }

        m_Position = CalculatePosition();

        glm::quat orientation = GetOrientation();
        m_ViewMatrix = glm::translate(glm::mat4(1.0f), m_Position) * glm::toMat4(orientation);
        m_ViewMatrix = glm::inverse(m_ViewMatrix);
        // Let the dynamic clipping update when the distance changes (zoom)
        UpdateProjection();
    }

    std::pair<float, float> EditorCamera::PanSpeed() const
    {
        float x = std::min(m_ViewportWidth / 1000.0f, 2.4f);
        float xFactor = 0.0366f * (x * x) - 0.1778f * x + 0.3021f;

        float y = std::min(m_ViewportHeight / 1000.0f, 2.4f);
        float yFactor = 0.0366f * (y * y) - 0.1778f * y + 0.3021f;

        return { xFactor, yFactor };
    }

    float EditorCamera::RotationSpeed() const
    {
        return 0.8f;
    }

    float EditorCamera::ZoomSpeed() const
    {
        float speed = m_Distance * 0.5f;
        return std::max(speed, 0.5f);
    }

    void EditorCamera::OnUpdate([[maybe_unused]] Timestep ts, bool allowKeyMovement)
    {
        const glm::vec2& mouse{ Input::GetMouseX(), Input::GetMouseY() };
        glm::vec2 delta = (mouse - m_InitialMousePosition) * 0.003f;
        m_InitialMousePosition = mouse;

        // The button was pressed outside the view (e.g. a right click in the Hierarchy): no mouse navigation, the
        // keyboard and the wheel work
        if (!m_MouseNavigation)
        {
        }
        // 1. Mouse control with the Alt key (Orbit, Pan, Zoom)
        else if (Input::IsKeyPressed(Key::LeftAlt))
        {
            if (m_CameraMode == EditorCameraMode::Orthographic2D)
            {
                if (Input::IsMouseButtonPressed(Mouse::ButtonMiddle))
                    MousePan2D(delta);
                else if (Input::IsMouseButtonPressed(Mouse::ButtonRight))
                    MouseZoom2D(delta.y);
            }
            else
            {
                if (Input::IsMouseButtonPressed(Mouse::ButtonMiddle))
                    MousePan(delta);
                else if (Input::IsMouseButtonPressed(Mouse::ButtonLeft))
                    MouseRotate(delta);
                else if (Input::IsMouseButtonPressed(Mouse::ButtonRight))
                    MouseZoom(delta.y);
            }
        }
        // 2. Right-click free look (Unreal / Unity style RMB Rotate)
        else if (Input::IsMouseButtonPressed(Mouse::ButtonRight))
        {
            if (m_CameraMode == EditorCameraMode::Perspective3D)
                MouseRotate(delta);
            else
                MousePan2D(delta);
        }

        // 3. WASD + QE camera movement (W: forward, S: back, A: left, D: right, E: up, Q: down)
        if (allowKeyMovement)
        {
        // Key movement speeds up too when far away (at 3000 m, 12 m/s stayed below a pixel)
        float moveSpeed = std::max(12.0f, m_Distance * 0.5f);
        if (m_CameraMode == EditorCameraMode::Orthographic2D)
            moveSpeed = m_OrthographicSize * 2.0f;

        if (Input::IsKeyPressed(Key::LeftShift))
            moveSpeed *= 2.5f;

        glm::vec3 moveDir(0.0f);
        if (m_CameraMode == EditorCameraMode::Perspective3D)
        {
            if (Input::IsKeyPressed(Key::W)) moveDir += GetForwardDirection();
            if (Input::IsKeyPressed(Key::S)) moveDir -= GetForwardDirection();
            if (Input::IsKeyPressed(Key::A)) moveDir -= GetRightDirection();
            if (Input::IsKeyPressed(Key::D)) moveDir += GetRightDirection();
            if (Input::IsKeyPressed(Key::E)) moveDir += GetUpDirection();
            if (Input::IsKeyPressed(Key::Q)) moveDir -= GetUpDirection();
        }
        else // Orthographic2D
        {
            if (Input::IsKeyPressed(Key::W)) moveDir.y += 1.0f;
            if (Input::IsKeyPressed(Key::S)) moveDir.y -= 1.0f;
            if (Input::IsKeyPressed(Key::A)) moveDir.x -= 1.0f;
            if (Input::IsKeyPressed(Key::D)) moveDir.x += 1.0f;
        }

        if (glm::length(moveDir) > 0.001f)
        {
            moveDir = glm::normalize(moveDir);
            m_FocalPoint += moveDir * moveSpeed * (float)ts;
        }
        }

        // Scroll zoom: read by polling (independent of ImGui swallowing the event). The event path
        // (OnMouseScroll) is empty on purpose, so it is not applied twice. Only while the mouse is
        // over the view (Unity: the wheel scrolls the window under it)
        if (m_ScrollEnabled)
            ApplyScroll();

        UpdateView();
    }

    void EditorCamera::ApplyScroll()
    {
        float scrollDelta = Input::GetMouseScrollDelta();
        if (scrollDelta != 0.0f)
        {
            if (m_CameraMode == EditorCameraMode::Orthographic2D)
                MouseZoom2D(-scrollDelta * 0.1f);
            else
                MouseZoom(scrollDelta * 0.1f);
        }
    }

    void EditorCamera::UpdateScrollOnly()
    {
        ApplyScroll();
        UpdateView();
    }

    void EditorCamera::OnEvent(Event& e)
    {
        EventDispatcher dispatcher(e);
        dispatcher.Dispatch<MouseScrolledEvent>(CQ_BIND_EVENT_FN(EditorCamera::OnMouseScroll));
    }

    bool EditorCamera::OnMouseScroll([[maybe_unused]] MouseScrolledEvent& e)
    {
        // Empty on purpose: the scroll is applied by polling in OnUpdate. If the event path stayed
        // on as well, it would zoom twice (when ImGui does not swallow it).
        return false;
    }

    void EditorCamera::MousePan2D(const glm::vec2& delta)
    {
        auto [xSpeed, ySpeed] = PanSpeed();
        m_FocalPoint.x += -delta.x * xSpeed * m_OrthographicSize * 2.0f;
        m_FocalPoint.y += delta.y * ySpeed * m_OrthographicSize * 2.0f;
        m_FocalPoint.z = 0.0f;
    }

    void EditorCamera::MouseZoom2D(float delta)
    {
        m_OrthographicSize -= delta * m_OrthographicSize;
        // Practically unlimited like 3D (it used to be clamped to 1..500); the multiplicative step never
        // reaches zero
        m_OrthographicSize = std::clamp(m_OrthographicSize, 0.01f, 1.0e6f);
        UpdateProjection();
    }

    void EditorCamera::MousePan(const glm::vec2& delta)
    {
        auto [xSpeed, ySpeed] = PanSpeed();
        m_FocalPoint += -GetRightDirection() * delta.x * xSpeed * m_Distance;
        m_FocalPoint += GetUpDirection() * delta.y * ySpeed * m_Distance;
    }

    void EditorCamera::MouseRotate(const glm::vec2& delta)
    {
        float yawSign = GetUpDirection().y < 0 ? -1.0f : 1.0f;
        m_Yaw += yawSign * delta.x * RotationSpeed();
        m_Pitch += delta.y * RotationSpeed();
    }

    void EditorCamera::MouseZoom(float delta)
    {
        m_Distance -= delta * ZoomSpeed();
        if (m_Distance < 1.0f)
        {
            m_FocalPoint += GetForwardDirection();
            m_Distance = 1.0f;
        }
    }

    glm::vec3 EditorCamera::GetUpDirection() const
    {
        return glm::rotate(GetOrientation(), glm::vec3(0.0f, 1.0f, 0.0f));
    }

    glm::vec3 EditorCamera::GetRightDirection() const
    {
        return glm::rotate(GetOrientation(), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    glm::vec3 EditorCamera::GetForwardDirection() const
    {
        return glm::rotate(GetOrientation(), glm::vec3(0.0f, 0.0f, -1.0f));
    }

    glm::vec3 EditorCamera::CalculatePosition() const
    {
        return m_FocalPoint - GetForwardDirection() * m_Distance;
    }

    glm::quat EditorCamera::GetOrientation() const
    {
        return glm::quat(glm::vec3(-m_Pitch, -m_Yaw, 0.0f));
    }
}
