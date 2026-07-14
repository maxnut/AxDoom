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

    Transform& getTransform() { return m_transform; }
    Camera& getCamera() { return m_camera; }

private:
    void computeProjectionMatrix(const glm::vec2& size, float vfov, float ratio);
    void computeViewMatrix();

private:
    Camera m_camera;
    Transform m_transform;
    float m_horizontalFov = 90.f;
    glm::vec2 m_size{1,1};
};
