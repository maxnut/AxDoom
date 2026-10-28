#include "engine/core/window.hpp"
#include "utils.hpp"

Window::Window() {
    m_inputHandle = attachInput(m_input);
}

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

InputHandle Window::attachInput(Input& input) {
    m_inputs.push_back(&input);
    return {*this, input};
}

void Window::detachInput(Input& input) {
    std::erase(m_inputs, &input);
}

void InputHandle::detach() {
    if (m_window && m_input) m_window->detachInput(*m_input);
}

void Window::customCharCallback(GLFWwindow* window, unsigned int codepoint) {
#ifdef AXDOOM_DEBUG
    ImGuiIO& io = ImGui::GetIO();
    io.AddInputCharacter(codepoint);
#endif
}

void Window::scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    Window* w = (Window*)glfwGetWindowUserPointer(window);
    for (Input* ptr : w->m_inputs) {
        ptr->scrollCallback(xoffset, yoffset);
    }

#ifdef AXDOOM_DEBUG
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseWheelEvent(xoffset, yoffset);
#endif
}

void Window::keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    Window* w = (Window*)glfwGetWindowUserPointer(window);
    for (Input* ptr : w->m_inputs) {
        ptr->keyCallback(key, scancode, action, mods);
    }

#ifdef AXDOOM_DEBUG
    if (action != GLFW_PRESS && action != GLFW_RELEASE) return;

    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl,
                   (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) ||
                       (glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Shift,
                   (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) ||
                       (glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Alt,
                   (glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS) ||
                       (glfwGetKey(window, GLFW_KEY_RIGHT_ALT) == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Super,
                   (glfwGetKey(window, GLFW_KEY_LEFT_SUPER) == GLFW_PRESS) ||
                       (glfwGetKey(window, GLFW_KEY_RIGHT_SUPER) == GLFW_PRESS));

    ImGuiKey imgui_key = utils::keyToImGuiKey((Key)key);
    io.AddKeyEvent(imgui_key, (action == GLFW_PRESS));
    io.SetKeyEventNativeData(imgui_key, key, scancode); // To support legacy indexing (<1.87 user code)
#endif
}

void Window::mouseCallback(GLFWwindow* window, double x, double y) {
    Window* w = (Window*)glfwGetWindowUserPointer(window);
    for (Input* ptr : w->m_inputs) {
        ptr->mouseCallback(x, y);
    }

#ifdef AXDOOM_DEBUG
    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent((float)x, (float)y);
#endif
}

void Window::buttonCallback(GLFWwindow* window, int button, int action, int mods) {
    Window* w = (Window*)glfwGetWindowUserPointer(window);
    for (Input* ptr : w->m_inputs) {
        ptr->buttonCallback(button, action, mods);
    }

#ifdef AXDOOM_DEBUG
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseButtonEvent(button, action == GLFW_PRESS);
#endif
}