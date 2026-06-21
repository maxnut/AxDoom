#include "engine/core/input.hpp"
#include "engine/core/window.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>

ImGuiKey keyToImGuiKey(Key key) {
    switch (key){
        case Key::Tab: return ImGuiKey_Tab;
        case Key::Left: return ImGuiKey_LeftArrow;
        case Key::Right: return ImGuiKey_RightArrow;
        case Key::Up: return ImGuiKey_UpArrow;
        case Key::Down: return ImGuiKey_DownArrow;
        case Key::Page_up: return ImGuiKey_PageUp;
        case Key::Page_down: return ImGuiKey_PageDown;
        case Key::Home: return ImGuiKey_Home;
        case Key::End: return ImGuiKey_End;
        case Key::Insert: return ImGuiKey_Insert;
        case Key::Delete: return ImGuiKey_Delete;
        case Key::Backspace: return ImGuiKey_Backspace;
        case Key::Space: return ImGuiKey_Space;
        case Key::Enter: return ImGuiKey_Enter;
        case Key::Escape: return ImGuiKey_Escape;
        case Key::Apostrophe: return ImGuiKey_Apostrophe;
        case Key::Comma: return ImGuiKey_Comma;
        case Key::Minus: return ImGuiKey_Minus;
        case Key::Period: return ImGuiKey_Period;
        case Key::Slash: return ImGuiKey_Slash;
        case Key::Semicolon: return ImGuiKey_Semicolon;
        case Key::Equal: return ImGuiKey_Equal;
        case Key::Left_bracket: return ImGuiKey_LeftBracket;
        case Key::Backslash: return ImGuiKey_Backslash;
        case Key::Right_bracket: return ImGuiKey_RightBracket;
        case Key::Grave_accent: return ImGuiKey_GraveAccent;
        case Key::Caps_lock: return ImGuiKey_CapsLock;
        case Key::Scroll_lock: return ImGuiKey_ScrollLock;
        case Key::Num_lock: return ImGuiKey_NumLock;
        case Key::Print_screen: return ImGuiKey_PrintScreen;
        case Key::Pause: return ImGuiKey_Pause;
        case Key::Kp_0: return ImGuiKey_Keypad0;
        case Key::Kp_1: return ImGuiKey_Keypad1;
        case Key::Kp_2: return ImGuiKey_Keypad2;
        case Key::Kp_3: return ImGuiKey_Keypad3;
        case Key::Kp_4: return ImGuiKey_Keypad4;
        case Key::Kp_5: return ImGuiKey_Keypad5;
        case Key::Kp_6: return ImGuiKey_Keypad6;
        case Key::Kp_7: return ImGuiKey_Keypad7;
        case Key::Kp_8: return ImGuiKey_Keypad8;
        case Key::Kp_9: return ImGuiKey_Keypad9;
        case Key::Kp_decimal: return ImGuiKey_KeypadDecimal;
        case Key::Kp_divide: return ImGuiKey_KeypadDivide;
        case Key::Kp_multiply: return ImGuiKey_KeypadMultiply;
        case Key::Kp_subtract: return ImGuiKey_KeypadSubtract;
        case Key::Kp_add: return ImGuiKey_KeypadAdd;
        case Key::Kp_enter: return ImGuiKey_KeypadEnter;
        case Key::Kp_equal: return ImGuiKey_KeypadEqual;
        case Key::Left_shift: return ImGuiKey_LeftShift;
        case Key::Left_control: return ImGuiKey_LeftCtrl;
        case Key::Left_alt: return ImGuiKey_LeftAlt;
        case Key::Left_super: return ImGuiKey_LeftSuper;
        case Key::Right_shift: return ImGuiKey_RightShift;
        case Key::Right_control: return ImGuiKey_RightCtrl;
        case Key::Right_alt: return ImGuiKey_RightAlt;
        case Key::Right_super: return ImGuiKey_RightSuper;
        case Key::Menu: return ImGuiKey_Menu;
        case Key::Zero: return ImGuiKey_0;
        case Key::One: return ImGuiKey_1;
        case Key::Two: return ImGuiKey_2;
        case Key::Three: return ImGuiKey_3;
        case Key::Four: return ImGuiKey_4;
        case Key::Five: return ImGuiKey_5;
        case Key::Six: return ImGuiKey_6;
        case Key::Seven: return ImGuiKey_7;
        case Key::Eight: return ImGuiKey_8;
        case Key::Nine: return ImGuiKey_9;
        case Key::A: return ImGuiKey_A;
        case Key::B: return ImGuiKey_B;
        case Key::C: return ImGuiKey_C;
        case Key::D: return ImGuiKey_D;
        case Key::E: return ImGuiKey_E;
        case Key::F: return ImGuiKey_F;
        case Key::G: return ImGuiKey_G;
        case Key::H: return ImGuiKey_H;
        case Key::I: return ImGuiKey_I;
        case Key::J: return ImGuiKey_J;
        case Key::K: return ImGuiKey_K;
        case Key::L: return ImGuiKey_L;
        case Key::M: return ImGuiKey_M;
        case Key::N: return ImGuiKey_N;
        case Key::O: return ImGuiKey_O;
        case Key::P: return ImGuiKey_P;
        case Key::Q: return ImGuiKey_Q;
        case Key::R: return ImGuiKey_R;
        case Key::S: return ImGuiKey_S;
        case Key::T: return ImGuiKey_T;
        case Key::U: return ImGuiKey_U;
        case Key::V: return ImGuiKey_V;
        case Key::W: return ImGuiKey_W;
        case Key::X: return ImGuiKey_X;
        case Key::Y: return ImGuiKey_Y;
        case Key::Z: return ImGuiKey_Z;
        case Key::F1: return ImGuiKey_F1;
        case Key::F2: return ImGuiKey_F2;
        case Key::F3: return ImGuiKey_F3;
        case Key::F4: return ImGuiKey_F4;
        case Key::F5: return ImGuiKey_F5;
        case Key::F6: return ImGuiKey_F6;
        case Key::F7: return ImGuiKey_F7;
        case Key::F8: return ImGuiKey_F8;
        case Key::F9: return ImGuiKey_F9;
        case Key::F10: return ImGuiKey_F10;
        case Key::F11: return ImGuiKey_F11;
        case Key::F12: return ImGuiKey_F12;
        case Key::F13: return ImGuiKey_F13;
        case Key::F14: return ImGuiKey_F14;
        case Key::F15: return ImGuiKey_F15;
        case Key::F16: return ImGuiKey_F16;
        case Key::F17: return ImGuiKey_F17;
        case Key::F18: return ImGuiKey_F18;
        case Key::F19: return ImGuiKey_F19;
        case Key::F20: return ImGuiKey_F20;
        case Key::F21: return ImGuiKey_F21;
        case Key::F22: return ImGuiKey_F22;
        case Key::F23: return ImGuiKey_F23;
        case Key::F24: return ImGuiKey_F24;
        default: return ImGuiKey_None;
    }
}

std::vector<Input*> Input::s_inputs;

Input::Input() {
    s_inputs.push_back(this);
}

Input::~Input() {
    if(s_inputs.empty()) return;
    std::erase(s_inputs, this);
}

void Input::customCharCallback(GLFWwindow* window, unsigned int codepoint) {
    ImGuiIO& io = ImGui::GetIO();
    io.AddInputCharacter(codepoint);
}

void Input::scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    for(Input* ptr : s_inputs) {
        ptr->m_scrollPosition += glm::vec2(xoffset, yoffset);
    }

    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseWheelEvent(xoffset, yoffset);
}

void Input::keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    if (action != GLFW_PRESS && action != GLFW_RELEASE)
        return;

    for(Input* ptr : s_inputs) {
        ButtonState& state = ptr->m_keys[key];
        state.m_down = (action == GLFW_PRESS);
        if(state.m_down) state.m_framePressed = ptr->m_inputFrame;
        else state.m_frameReleased = ptr->m_inputFrame;
    }

    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl,  (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) || (glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Shift, (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT)   == GLFW_PRESS) || (glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT)   == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Alt,   (glfwGetKey(window, GLFW_KEY_LEFT_ALT)     == GLFW_PRESS) || (glfwGetKey(window, GLFW_KEY_RIGHT_ALT)     == GLFW_PRESS));
    io.AddKeyEvent(ImGuiMod_Super, (glfwGetKey(window, GLFW_KEY_LEFT_SUPER)   == GLFW_PRESS) || (glfwGetKey(window, GLFW_KEY_RIGHT_SUPER)   == GLFW_PRESS));

    ImGuiKey imgui_key = keyToImGuiKey((Key)key);
    io.AddKeyEvent(imgui_key, (action == GLFW_PRESS));
    io.SetKeyEventNativeData(imgui_key, key, scancode); // To support legacy indexing (<1.87 user code)
}

void Input::mouseCallback(GLFWwindow* window, double x, double y) {
    static bool first = true;
    for(Input* ptr : s_inputs) {
        ptr->m_mousePosition.x = x;
        ptr->m_mousePosition.y = y;

        if (first){
            ptr->m_lastMousePosition = ptr->m_mousePosition;
        }
    }
    first = false;
    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent((float)x, (float)y);
}

void Input::buttonCallback(GLFWwindow* window, int button, int action, int mods) {
    for(Input* ptr : s_inputs) {
        ButtonState& state = ptr->m_mouseButtons[button];
        state.m_down = action;
        if(state.m_down) state.m_framePressed = ptr->m_inputFrame;
        else state.m_frameReleased = ptr->m_inputFrame;
    }

    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseButtonEvent(button, action == GLFW_PRESS);
}

void Input::init(Window* window) {
	glfwSetCursorPosCallback(window->getHandle(), mouseCallback);
	glfwSetMouseButtonCallback(window->getHandle(), buttonCallback);
	glfwSetKeyCallback(window->getHandle(), keyCallback);
	glfwSetScrollCallback(window->getHandle(), scrollCallback);
	glfwSetCharCallback(window->getHandle(), customCharCallback);
}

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