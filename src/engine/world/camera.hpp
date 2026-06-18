#pragma once

#include <glm/mat4x4.hpp>

class Camera {
public:
    glm::mat4x4 m_view{1.f};
    glm::mat4x4 m_proj{1.f};
    glm::vec3 m_cameraUp;
    glm::vec3 m_cameraRight;
    glm::vec3 m_cameraForward;
    glm::vec3 m_cameraPosition;
};