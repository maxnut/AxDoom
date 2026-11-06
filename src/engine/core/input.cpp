#include "engine/core/input.hpp"
#include "GLFW/glfw3.h"
#include "engine/core/window.hpp"

void Input::update() {
    m_lastMousePosition = m_mousePosition;
    m_lastScrollPosition = m_scrollPosition;
    m_inputFrame++;
}

bool Input::isKeyPressed(Key key) const {
    const ButtonState& state = m_keys[(int)key];
    return state.m_down && state.m_framePressed == m_inputFrame;
}

bool Input::isKeyReleased(Key key) const {
    const ButtonState& state = m_keys[(int)key];
    return !state.m_down && state.m_frameReleased == m_inputFrame;
}

bool Input::isKeyHeld(Key key) const {
    return m_keys[(int)key].m_down;
}

bool Input::isMousePressed(MouseButton key) const {
    const ButtonState& state = m_mouseButtons[(int)key];
    return state.m_down && state.m_framePressed == m_inputFrame;
}

bool Input::isMouseReleased(MouseButton key) const {
    const ButtonState& state = m_mouseButtons[(int)key];
    return !state.m_down && state.m_frameReleased == m_inputFrame;
}

bool Input::isMouseHeld(MouseButton key) const {
    return m_mouseButtons[(int)key].m_down;
}

void Input::scrollCallback(double xoffset, double yoffset) {
    m_scrollPosition += glm::vec2(xoffset, yoffset);
    if(!m_mouseEnabled) {
        m_lastScrollPosition = m_scrollPosition;
    }
}

void Input::keyCallback(int key, int scancode, int action, int mods) {
    if (action == GLFW_PRESS || action == GLFW_RELEASE) {
        ButtonState& state = m_keys[key];
        state.m_down = (action == GLFW_PRESS);
        if (state.m_down)
            state.m_framePressed = m_inputFrame;
        else
            state.m_frameReleased = m_inputFrame;
    }

    m_events.push_back({(Key)key, action != GLFW_RELEASE});
}

void Input::mouseCallback(double x, double y) {
    m_mousePosition.x = x;
    m_mousePosition.y = y;

    if(!m_mouseEnabled) {
        m_lastMousePosition = m_mousePosition;
    }
}

void Input::buttonCallback(int button, int action, int mods) {
    ButtonState& state = m_mouseButtons[button];
    state.m_down = action;
    if (state.m_down)
        state.m_framePressed = m_inputFrame;
    else
        state.m_frameReleased = m_inputFrame;

    m_events.push_back({(MouseButton)button, state.m_down});
}

void Input::onAttach(Window& window) {
    double x, y;
    glfwGetCursorPos(window.getHandle(), &x, &y);
    m_mousePosition = m_lastMousePosition = {x, y};
}