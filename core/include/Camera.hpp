#pragma once
#include "Config.hpp"

#define GLM_ENABLE_EXPERIMENTAL 
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

enum class CameraType
{
    PERSPECTIVE,
    ORTHOGRAPHIC
};

enum class CameraMode
{
    FREE_FLY,     // Voa livremente
    FIRST_PERSON, // FPS camera
    ORBIT,        // Orbita em torno de target
    FIXED         // Posição fixa
};

class Camera
{
private:
    CameraType m_type;
    CameraMode m_mode;
    
    // Position and orientation
    glm::vec3 m_position;
    glm::vec3 m_target;
    glm::vec3 m_up;
    glm::quat m_orientation;

    // Perspective projection parameters
    float m_fov;
    float m_aspectRatio;
    float m_nearPlane;
    float m_farPlane;

    // Orthographic projection parameters
    float m_left, m_right, m_bottom, m_top;

    // Computed matrices
    mutable glm::mat4 m_viewMatrix;
    mutable glm::mat4 m_projectionMatrix;
    mutable glm::mat4 m_viewProjectionMatrix;
    mutable bool m_viewDirty;
    mutable bool m_projectionDirty;

    // Movement parameters
    float m_moveSpeed;
    float m_rotationSpeed;
    float m_mouseSensitivity;

    // FPS camera specific
    float m_pitch; // X-axis rotation
    float m_yaw;   // Y-axis rotation
    float m_roll;  // Z-axis rotation

    // Orbit camera specific
    glm::vec3 m_orbitCenter;
    float m_orbitDistance;

public:
    Camera(CameraType type = CameraType::PERSPECTIVE, CameraMode mode = CameraMode::FREE_FLY);
    ~Camera() = default;

    // Setup methods
    void SetPerspective(float fov, float aspectRatio, float nearPlane, float farPlane);
    void SetOrthographic(float left, float right, float bottom, float top, float nearPlane, float farPlane);
    void SetLookAt(const glm::vec3& position, const glm::vec3& target, const glm::vec3& up = glm::vec3(0, 1, 0));

    // Position and orientation
    void SetPosition(const glm::vec3& position);
    void SetTarget(const glm::vec3& target);
    void SetOrientation(const glm::quat& orientation);

    // FPS camera controls
    void Move(const glm::vec3& direction, float deltaTime);
    void MoveForward(float distance);
    void MoveRight(float distance);
    void MoveUp(float distance);
    void Rotate(float pitch, float yaw, float roll = 0.0f);
    void MouseLook(float deltaX, float deltaY);

    // Orbit camera controls
    void OrbitAround(const glm::vec3& center, float distance);
    void OrbitRotate(float deltaTheta, float deltaPhi);

    // Matrix access
    const glm::mat4& GetViewMatrix() const;
    const glm::mat4& GetProjectionMatrix() const;
    const glm::mat4& GetViewProjectionMatrix() const;

    // Getters
    const glm::vec3& GetPosition() const { return m_position; }
    const glm::vec3& GetTarget() const { return m_target; }
    const glm::vec3& GetUp() const { return m_up; }
    glm::vec3 GetForward() const;
    glm::vec3 GetRight() const;

    float GetFOV() const { return m_fov; }
    float GetAspectRatio() const { return m_aspectRatio; }

    // Settings
    void SetMoveSpeed(float speed) { m_moveSpeed = speed; }
    void SetRotationSpeed(float speed) { m_rotationSpeed = speed; }
    void SetMouseSensitivity(float sensitivity) { m_mouseSensitivity = sensitivity; }

private:
    void UpdateViewMatrix() const;
    void UpdateProjectionMatrix() const;
    void UpdateFromQuaternion();
};
