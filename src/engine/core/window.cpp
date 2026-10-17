#include "engine/core/window.hpp"

Window::~Window() {
    if (m_handle) glfwDestroyWindow(m_handle);
}

GLFWwindow* Window::getHandle() {
    return m_handle;
}
Input& Window::getInput() {
    return m_input;
}

bool Window::shouldClose() {
    return glfwWindowShouldClose(m_handle);
}
void Window::close() {
    glfwSetWindowShouldClose(m_handle, GLFW_TRUE);
}
void Window::pollEvents() {
    m_input.update();
    glfwPollEvents();
}

glm::ivec2 Window::getSize() {
    int width, height;
    glfwGetWindowSize(m_handle, &width, &height);
    return glm::ivec2(width, height);
}

void Window::setSize(glm::ivec2 resolution) {
    glfwSetWindowSize(m_handle, resolution.x, resolution.y);
}

void Window::setCursorMode(CursorMode mode) {
    if (mode != getCursorMode()) glfwSetInputMode(m_handle, GLFW_CURSOR, mode);
}
CursorMode Window::getCursorMode() const {
    return (CursorMode)glfwGetInputMode(m_handle, GLFW_CURSOR);
}

bool Window::isFullscreen() const {
    return glfwGetWindowMonitor(m_handle) != nullptr;
}
void Window::setFullscreen(bool fullscreen) {
    GLFWmonitor* monitor = glfwGetPrimaryMonitor();
    if (fullscreen) {
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        glfwSetWindowMonitor(m_handle, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
        return;
    }
    auto res = getSize();
    glfwSetWindowMonitor(m_handle, nullptr, 0, 100, res.x, res.y, 0);
    glfwSetWindowAttrib(m_handle, GLFW_DECORATED, GLFW_TRUE);
}

void Window::setTitle(const char* title) {
    glfwSetWindowTitle(m_handle, title);
}