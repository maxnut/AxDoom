#include "platform/vulkan/vk_window.hpp"
#include "settings.hpp"

VulkanWindow::VulkanWindow(int width, int height, const char* title) {
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_DECORATED, GLFW_TRUE);
    m_handle = glfwCreateWindow(settings::get("window.resolution.width", width),
                                settings::get("window.resolution.height", height),
                                title,
                                nullptr,
                                nullptr);
    glfwSetWindowUserPointer(m_handle, this);
    glfwSetInputMode(m_handle, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    glfwSetWindowSizeCallback(m_handle, [](GLFWwindow* window, int w, int h) {
        settings::set("window.resolution.width", w);
        settings::set("window.resolution.height", h);
    });

    m_subscriptions.push_back(settings::addCallback(
        "display.fullscreen", [&]() { setFullscreen(settings::get<bool>("display.fullscreen")); }));
    setFullscreen(settings::get<bool>("display.fullscreen", false));

    glfwSetCursorPosCallback(m_handle, mouseCallback);
    glfwSetMouseButtonCallback(m_handle, buttonCallback);
    glfwSetKeyCallback(m_handle, keyCallback);
    glfwSetScrollCallback(m_handle, scrollCallback);
    glfwSetCharCallback(m_handle, customCharCallback);
}