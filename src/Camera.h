#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

// First-person camera. Yaw/pitch in radians, yaw 0 looks toward +X.
struct Camera {
    glm::vec3 pos{0.0f, 1.62f, 0.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;
    float fov = 75.0f;

    glm::vec3 forward() const {
        float cp = std::cos(pitch);
        return glm::vec3(std::cos(yaw) * cp, std::sin(pitch), std::sin(yaw) * cp);
    }

    glm::mat4 view() const {
        return glm::lookAt(pos, pos + forward(), glm::vec3(0, 1, 0));
    }

    glm::mat4 projection(float aspect) const {
        return glm::perspective(glm::radians(fov), aspect, 0.05f, 120.0f);
    }

    void rotate(float dx, float dy, float sensitivity = 0.0022f) {
        yaw += dx * sensitivity;
        pitch -= dy * sensitivity;
        pitch = std::clamp(pitch, -1.45f, 1.45f);
    }
};