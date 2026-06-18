#include "engine/world/aabb.hpp"

#include <cfloat>
#include <glm/geometric.hpp>

bool AABB::testFrustum(const std::array<glm::vec4, 6>& frustumPlanes) const {
    for (int i = 0; i < 6; ++i) {
        const glm::vec4& plane = frustumPlanes[i];
        glm::vec3 normal(plane);
        float d = plane.w;
        
        glm::vec3 vertex(
            plane.x > 0 ? m_transformedMax.x : m_transformedMin.x,
            plane.y > 0 ? m_transformedMax.y : m_transformedMin.y,
            plane.z > 0 ? m_transformedMax.z : m_transformedMin.z
        );
        
        if (glm::dot(normal, vertex) + d < 0) {
            return false;
        }
    }
    
    return true;
}

void AABB::transform(const glm::mat4x4& model) {
    glm::vec3 corners[8] = {
        {m_min.x, m_min.y, m_min.z},
        {m_max.x, m_min.y, m_min.z},
        {m_min.x, m_max.y, m_min.z},
        {m_max.x, m_max.y, m_min.z},

        {m_min.x, m_min.y, m_max.z},
        {m_max.x, m_min.y, m_max.z},
        {m_min.x, m_max.y, m_max.z},
        {m_max.x, m_max.y, m_max.z}
    };

    glm::vec3 newMin(FLT_MAX);
    glm::vec3 newMax(-FLT_MAX);

    for (int i = 0; i < 8; i++) {
        glm::vec3 transformed =
            glm::vec3(model * glm::vec4(corners[i], 1.0f));

        newMin = glm::min(newMin, transformed);
        newMax = glm::max(newMax, transformed);
    }

    m_transformedMin = newMin;
    m_transformedMax = newMax;
}