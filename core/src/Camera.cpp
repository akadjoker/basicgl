#include "pch.h"
#include "Camera.hpp"
#include "Math.hpp"


Camera::Camera(CameraType type, CameraMode mode)
    : m_type(type), m_mode(mode),
      m_position(0, 0, 5), m_target(0, 0, 0), m_up(0, 1, 0),
      m_fov(glm::radians(45.0f)), m_aspectRatio(16.0f / 9.0f),
      m_nearPlane(0.1f), m_farPlane(1000.0f),
      m_left(-10), m_right(10), m_bottom(-10), m_top(10),
      m_viewDirty(true), m_projectionDirty(true),
      m_moveSpeed(5.0f), m_rotationSpeed(10.0f), m_mouseSensitivity(0.1f),
      m_pitch(0), m_yaw(0), m_roll(0),
      m_orbitCenter(0, 0, 0), m_orbitDistance(10.0f)
{
    m_orientation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f); // Identity quaternion
}

void Camera::SetPerspective(float fov, float aspectRatio, float nearPlane, float farPlane)
{
    m_type = CameraType::PERSPECTIVE;
    m_fov = fov;
    m_aspectRatio = aspectRatio;
    m_nearPlane = nearPlane;
    m_farPlane = farPlane;
    m_projectionDirty = true;
}

void Camera::SetOrthographic(float left, float right, float bottom, float top, float nearPlane, float farPlane)
{
    m_type = CameraType::ORTHOGRAPHIC;
    m_left = left;
    m_right = right;
    m_bottom = bottom;
    m_top = top;
    m_nearPlane = nearPlane;
    m_farPlane = farPlane;
    m_projectionDirty = true;
}

void Camera::SetLookAt(const glm::vec3& position, const glm::vec3& target, const glm::vec3& up)
{
    m_position = position;
    m_target = target;
    m_up = glm::normalize(up);

    // Calculate orientation quaternion from lookAt
    glm::vec3 forward = glm::normalize(target - position);
    glm::vec3 right = glm::normalize(glm::cross(forward, m_up));
    glm::vec3 trueUp = glm::cross(right, forward);

    // Create rotation matrix from basis vectors
    glm::mat3 rotMatrix(right, trueUp, -forward); // -forward because OpenGL uses -Z as forward
    m_orientation = glm::quat_cast(rotMatrix);

    m_viewDirty = true;
}

void Camera::SetPosition(const glm::vec3& position)
{
    m_position = position;
    m_viewDirty = true;
}

void Camera::SetTarget(const glm::vec3& target)
{
    m_target = target;
    m_viewDirty = true;
}

void Camera::SetOrientation(const glm::quat& orientation)
{
    m_orientation = glm::normalize(orientation);
    m_viewDirty = true;
}

void Camera::UpdateViewMatrix() const
{
    if (!m_viewDirty)
        return;

    switch (m_mode)
    {
    case CameraMode::FREE_FLY:
    case CameraMode::FIRST_PERSON:
    {
        // Use quaternion for rotation + translation
        glm::mat4 rotation = glm::mat4_cast(glm::conjugate(m_orientation));
        glm::mat4 translation = glm::translate(glm::mat4(1.0f), -m_position);
        m_viewMatrix = rotation * translation;
        break;
    }

    case CameraMode::ORBIT:
    {
        // Traditional lookAt matrix
        m_viewMatrix = glm::lookAt(m_position, m_target, m_up);
        break;
    }

    case CameraMode::FIXED:
    {
        m_viewMatrix = glm::translate(glm::mat4(1.0f), -m_position);
        break;
    }
    }

    m_viewDirty = false;
}

void Camera::UpdateProjectionMatrix() const
{
    if (!m_projectionDirty)
        return;

    if (m_type == CameraType::PERSPECTIVE)
    {
        m_projectionMatrix = glm::perspective(m_fov, m_aspectRatio, m_nearPlane, m_farPlane);
    }
    else
    {
        m_projectionMatrix = glm::ortho(m_left, m_right, m_bottom, m_top, m_nearPlane, m_farPlane);
    }

    m_projectionDirty = false;
}

void Camera::MouseLook(float deltaX, float deltaY)
{
    if (m_mode != CameraMode::FIRST_PERSON && m_mode != CameraMode::FREE_FLY)
        return;

    // Update angles
    m_yaw -= deltaX * m_mouseSensitivity;
    m_pitch -= deltaY * m_mouseSensitivity;

    // Clamp pitch to avoid gimbal lock
    m_pitch = Clamp(m_pitch, glm::radians(-89.0f), glm::radians(89.0f));

    // Create quaternion from Euler angles (YXZ order for FPS camera)
    glm::quat qPitch = glm::angleAxis(m_pitch, glm::vec3(1, 0, 0));
    glm::quat qYaw = glm::angleAxis(m_yaw, glm::vec3(0, 1, 0));
    glm::quat qRoll = glm::angleAxis(m_roll, glm::vec3(0, 0, 1));
    
    m_orientation = glm::normalize(qYaw * qPitch * qRoll);
    m_viewDirty = true;
}

glm::vec3 Camera::GetForward() const
{
    // Default forward is -Z, rotate by orientation
    return glm::rotate(m_orientation, glm::vec3(0, 0, -1));
}

glm::vec3 Camera::GetRight() const
{
    // Default right is +X, rotate by orientation
    return glm::rotate(m_orientation, glm::vec3(1, 0, 0));
}

void Camera::MoveForward(float distance)
{
    glm::vec3 forward = GetForward();
    m_position += forward * distance;
    m_viewDirty = true;
}

void Camera::MoveRight(float distance)
{
    glm::vec3 right = GetRight();
    m_position += right * distance;
    m_viewDirty = true;
}

void Camera::MoveUp(float distance)
{
    glm::vec3 up = glm::rotate(m_orientation, glm::vec3(0, 1, 0));
    m_position += up * distance;
    m_viewDirty = true;
}

void Camera::OrbitAround(const glm::vec3& center, float distance)
{
    m_mode = CameraMode::ORBIT;
    m_orbitCenter = center;
    m_orbitDistance = distance;

    // Position camera based on spherical coordinates
    float x = m_orbitCenter.x + m_orbitDistance * cos(m_pitch) * sin(m_yaw);
    float y = m_orbitCenter.y + m_orbitDistance * sin(m_pitch);
    float z = m_orbitCenter.z + m_orbitDistance * cos(m_pitch) * cos(m_yaw);

    m_position = glm::vec3(x, y, z);
    m_target = m_orbitCenter;

    m_viewDirty = true;
}

void Camera::OrbitRotate(float deltaTheta, float deltaPhi)
{
    m_yaw += deltaTheta * m_rotationSpeed;
    m_pitch += deltaPhi * m_rotationSpeed;

    // Clamp pitch for orbit camera
    m_pitch = Clamp(m_pitch, glm::radians(-89.0f), glm::radians(89.0f));

    OrbitAround(m_orbitCenter, m_orbitDistance);
}

void Camera::Move(const glm::vec3& direction, float deltaTime)
{
    glm::vec3 movement = direction * m_moveSpeed * deltaTime;

    if (m_mode == CameraMode::FIRST_PERSON || m_mode == CameraMode::FREE_FLY)
    {
        // Transform movement to world space using camera orientation
        glm::vec3 forward = GetForward();
        glm::vec3 right = GetRight();
        glm::vec3 up = glm::rotate(m_orientation, glm::vec3(0, 1, 0));

        glm::vec3 worldMovement = right * movement.x + up * movement.y + forward * movement.z;
        m_position += worldMovement;
        m_viewDirty = true;
    }
}

const glm::mat4& Camera::GetViewMatrix() const
{
    UpdateViewMatrix();
    return m_viewMatrix;
}

const glm::mat4& Camera::GetProjectionMatrix() const
{
    UpdateProjectionMatrix();
    return m_projectionMatrix;
}

const glm::mat4& Camera::GetViewProjectionMatrix() const
{
    UpdateViewMatrix();
    UpdateProjectionMatrix();
    
    m_viewProjectionMatrix = m_projectionMatrix * m_viewMatrix;
    return m_viewProjectionMatrix;
}

void Camera::Rotate(float pitch, float yaw, float roll)
{
    m_pitch += pitch;
    m_yaw += yaw;
    m_roll += roll;

    // Clamp pitch
    m_pitch = Clamp(m_pitch, glm::radians(-89.0f), glm::radians(89.0f));

    // Create quaternion from Euler angles
    glm::quat qPitch = glm::angleAxis(m_pitch, glm::vec3(1, 0, 0));
    glm::quat qYaw = glm::angleAxis(m_yaw, glm::vec3(0, 1, 0));
    glm::quat qRoll = glm::angleAxis(m_roll, glm::vec3(0, 0, 1));
    
    m_orientation = glm::normalize(qYaw * qPitch * qRoll);
    m_viewDirty = true;
}

void Camera::UpdateFromQuaternion()
{
    // Extract Euler angles from quaternion if needed
    glm::vec3 eulerAngles = glm::eulerAngles(m_orientation);
    m_pitch = eulerAngles.x;
    m_yaw = eulerAngles.y;
    m_roll = eulerAngles.z;
}
