#pragma once

#include "engine/world/camera.hpp"
#include "engine/world/transform.hpp"
#include "glm/vec2.hpp"

class DoomCamera {
public:
    DoomCamera();
    
    void update();
    
    void resize(const glm::vec2& size);
    void setFOV(float fov);
    void setFOVAspectRatio(float ratio);

    Transform& getTransform() { return m_transform; }
    Camera& getCamera() { return m_camera; }

private:
    void computeProjectionMatrix(const glm::vec2& size);
    void computeViewMatrix();

private:
    Camera m_camera;
    Transform m_transform;
    float m_fov = 1.04719755f, m_horizontalFov = 90.f, m_fovAspectRatio = 0.f;
    glm::vec2 m_size{1,1};
};
