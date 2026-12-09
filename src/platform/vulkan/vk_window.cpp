#include "platform/vulkan/vk_window.hpp"
#include "GLFW/glfw3.h"
#include "embedded_icon.hpp"
#include "settings.hpp"
#include "stb/stb_image.h"

VulkanWindow::VulkanWindow(int width, int height, const char* title) {
    if (settings::get("window.resolution.width", width) <= 0) {
        settings::set("window.resolution.width", width);
    }
    if (settings::get("window.resolution.height", height) <= 0) {
        settings::set("window.resolution.height", height);
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_DECORATED, GLFW_TRUE);
    m_handle = glfwCreateWindow(settings::get("window.resolution.width", width),
                                settings::get("window.resolution.height", height),
                                title,
                                nullptr,
                                nullptr);
    glfwSetWindowUserPointer(m_handle, this);

    int iconWidth, iconHeight;
    unsigned char* iconPixels =
        stbi_load_from_memory(g_iconPng, (int)g_iconPngSize, &iconWidth, &iconHeight, nullptr, 4);
    if (iconPixels) {
        GLFWimage icon{iconWidth, iconHeight, iconPixels};
        glfwSetWindowIcon(m_handle, 1, &icon);
        stbi_image_free(iconPixels);
    }
    glfwSetInputMode(m_handle, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

    glfwSetWindowSizeCallback(m_handle, [](GLFWwindow* window, int w, int h) {
        settings::set("window.resolution.width", w);
        settings::set("window.resolution.height", h);
    });

    glfwSetWindowMaximizeCallback(m_handle, [](GLFWwindow* window, int maximized) {
        settings::set("window.maximized", maximized == GLFW_TRUE ? true : false);
    });

    m_subscriptions.push_back(settings::addCallback(
        "display.fullscreen", [&]() { setFullscreen(settings::get<bool>("display.fullscreen")); }));
    setFullscreen(settings::get("display.fullscreen", false));
    if (settings::get("window.maximized", false)) glfwMaximizeWindow(m_handle);

    glfwSetCursorPosCallback(m_handle, mouseCallback);
    glfwSetMouseButtonCallback(m_handle, buttonCallback);
    glfwSetKeyCallback(m_handle, keyCallback);
    glfwSetScrollCallback(m_handle, scrollCallback);
    glfwSetCharCallback(m_handle, customCharCallback);

    m_inputHandle = attachInput(m_input);
}