#pragma once

#include <array>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <glm/mat4x4.hpp>

struct AABB {
    bool testFrustum(const std::array<glm::vec4, 6>& frustumPlanes) const;
    void transform(const glm::mat4x4& model);

    glm::vec3 m_min;
    glm::vec3 m_max;

    glm::vec3 m_transformedMin;
    glm::vec3 m_transformedMax;
};