#include "doom_camera.hpp"
#include "app.hpp"
#include "glm/gtc/type_ptr.hpp"
#include "glm/trigonometric.hpp"

DoomCamera::DoomCamera() {
    setFOV(m_horizontalFov);
    computeViewMatrix();
}

void DoomCamera::resize(const glm::vec2& size) {
    m_size = size;
    setFOV(m_horizontalFov);
}

void DoomCamera::computeProjectionMatrix(const glm::vec2& size, float vfov, float ratio) {
    // m_camera.m_proj = glm::infinitePerspectiveLH_ZO(vfov, size.x/size.y, 0.1f);
    float znear = 5 / 100.f;

    float* m = glm::value_ptr(m_camera.m_proj);

    memset(m, 0, sizeof(float) * 16);

    float f = 1.0f / tanf(glm::radians(vfov) * 0.5f);

    m[0] = f / ratio;
    m[5] = f;

    m[10] = 1.0f;
    m[11] = 1.0f;

    m[14] = -znear;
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
    Renderer* r = App::get()->getRenderer();
    m_horizontalFov = fov;
    float ratio = r->getRenderRatio();
    float mult = r->getRatioMultiplier();

    float fovratio = r->isTallScreen() ? ratio : 1.6f;

    float vfov = (float)(2 * glm::degrees(atan(tan(glm::radians(m_horizontalFov) / 2) / fovratio)));
    computeProjectionMatrix(m_size, vfov, ratio);
}