#include "engine/core/window.hpp"

#include "GLFW/glfw3.h"

Window::~Window() { if (m_handle) glfwDestroyWindow(m_handle); }

GLFWwindow* Window::getHandle() { return m_handle; }
Input& Window::getInput() { return m_input; }

bool Window::shouldClose() { return glfwWindowShouldClose(m_handle); }
void Window::close() { glfwSetWindowShouldClose(m_handle, GLFW_TRUE); }
void Window::pollEvents() { m_input.update(); glfwPollEvents(); }

glm::vec2 Window::getResolution() {
    int width, height;
    glfwGetWindowSize(m_handle, &width, &height);
    return glm::vec2(width, height);
}

void Window::setResolution(glm::vec2 resolution) {
    glfwSetWindowSize(m_handle, resolution.x, resolution.y);
}

void Window::setCursorMode(CursorMode mode) { if(mode != getCursorMode()) glfwSetInputMode(m_handle, GLFW_CURSOR, mode); }
CursorMode Window::getCursorMode() const { return (CursorMode)glfwGetInputMode(m_handle, GLFW_CURSOR); }

bool Window::isFullscreen() const { return glfwGetWindowMonitor(m_handle) != nullptr; }
void Window::setFullscreen(bool fullscreen) {
    if(fullscreen) {
        GLFWmonitor* monitor = glfwGetPrimaryMonitor();
        const GLFWvidmode* mode = glfwGetVideoMode(monitor);
        glfwSetWindowMonitor(m_handle, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
        return;
    }
    auto res = getResolution();
    glfwSetWindowAttrib(m_handle, GLFW_DECORATED, GLFW_TRUE);
    glfwSetWindowMonitor(m_handle, nullptr, 0, 0, res.x, res.y, 0);
}

void Window::setTitle(const char* title) { glfwSetWindowTitle(m_handle, title); }