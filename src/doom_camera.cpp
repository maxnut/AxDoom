#include "doom_camera.hpp"

DoomCamera::DoomCamera() {
    computeProjectionMatrix({1,1});
    computeViewMatrix();
}

void DoomCamera::resize(const glm::vec2& size) {
    m_size = size;
    setFOV(m_horizontalFov);
}

void DoomCamera::computeProjectionMatrix(const glm::vec2& size) {
    m_camera.m_proj = glm::infinitePerspectiveLH_ZO(m_fov, size.x/size.y, 0.1f);
    m_size = size;
}

void DoomCamera::computeViewMatrix() {
    m_camera.m_view = m_transform.getViewMatrix();
}

void DoomCamera::update() {
    computeViewMatrix();
    m_camera.m_cameraRight = m_transform.getRightVector();
    m_camera.m_cameraForward = m_transform.getForwardVector();
    m_camera.m_cameraUp = m_transform.getUpVector();
    m_camera.m_cameraPosition = m_transform.getGlobalPosition();
}

void DoomCamera::setFOV(float fov) {
    m_horizontalFov = fov;
    float horizontalFov = glm::radians(fov);
    float aspectRatio = m_fovAspectRatio == 0 ? m_size.x / m_size.y : m_fovAspectRatio;

    m_fov = 2.0f * atan(tan(horizontalFov * 0.5f) / aspectRatio);
    computeProjectionMatrix(m_size);
}

void DoomCamera::setFOVAspectRatio(float ratio) {
    m_fovAspectRatio = ratio;
    setFOV(m_horizontalFov);
}