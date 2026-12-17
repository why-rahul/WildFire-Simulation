#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

enum class CameraMovement
{
    Forward,
    Backward,
    Left,
    Right,
    Up,
    Down
};

class Camera
{
public:

    glm::vec3 Position{0.0f, 5.0f, 18.0f};

    glm::vec3 Front{0.0f, 0.0f, -1.0f};
    glm::vec3 Up{0.0f, 1.0f, 0.0f};
    glm::vec3 Right{1.0f, 0.0f, 0.0f};

    glm::vec3 WorldUp{0.0f, 1.0f, 0.0f};

    float Yaw = -90.0f;
    float Pitch = -10.0f;

    float MovementSpeed = 8.0f;
    float MouseSensitivity = 0.10f;
    float Zoom = 45.0f;

    Camera()
    {
        updateCameraVectors();
    }

    glm::mat4 getViewMatrix() const
    {
        return glm::lookAt(
            Position,
            Position + Front,
            Up
        );
    }

    void processKeyboard(
        CameraMovement direction,
        float deltaTime,
        bool fastMovement = false)
    {
        float velocity = MovementSpeed * deltaTime;

        if (fastMovement)
            velocity *= 2.5f;

        glm::vec3 horizontalFront =
            glm::normalize(glm::vec3(
                Front.x, 0.0f, Front.z
            ));

        switch (direction)
        {
            case CameraMovement::Forward:
                Position += horizontalFront * velocity;
                break;

            case CameraMovement::Backward:
                Position -= horizontalFront * velocity;
                break;

            case CameraMovement::Left:
                Position -= Right * velocity;
                break;

            case CameraMovement::Right:
                Position += Right * velocity;
                break;

            case CameraMovement::Up:
                Position += WorldUp * velocity;
                break;

            case CameraMovement::Down:
                Position -= WorldUp * velocity;
                break;
        }

        // Prevent the camera from going below ground.
        Position.y = std::max(Position.y, 0.5f);
    }

    void processMouseMovement(
        float xOffset,
        float yOffset)
    {
        Yaw += xOffset * MouseSensitivity;
        Pitch += yOffset * MouseSensitivity;

        Pitch = std::clamp(Pitch, -89.0f, 89.0f);

        updateCameraVectors();
    }

    void processMouseScroll(float yOffset)
    {
        Zoom -= yOffset;

        Zoom = std::clamp(Zoom, 20.0f, 75.0f);
    }

    void reset()
    {
        Position = glm::vec3(0.0f, 5.0f, 18.0f);

        Yaw = -90.0f;
        Pitch = -10.0f;
        Zoom = 45.0f;

        updateCameraVectors();
    }

private:

    void updateCameraVectors()
    {
        glm::vec3 direction;

        direction.x =
            std::cos(glm::radians(Yaw)) *
            std::cos(glm::radians(Pitch));

        direction.y =
            std::sin(glm::radians(Pitch));

        direction.z =
            std::sin(glm::radians(Yaw)) *
            std::cos(glm::radians(Pitch));

        Front = glm::normalize(direction);

        Right = glm::normalize(
            glm::cross(Front, WorldUp)
        );

        Up = glm::normalize(
            glm::cross(Right, Front)
        );
    }
};