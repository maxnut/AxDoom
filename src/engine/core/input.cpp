#include "engine/core/input.hpp"
#include "engine/core/window.hpp"

ImGuiKey Input::keyToImGuiKey(Key key) {
    switch (key) {
    case Key::Tab:
        return ImGuiKey_Tab;
    case Key::Left:
        return ImGuiKey_LeftArrow;
    case Key::Right:
        return ImGuiKey_RightArrow;
    case Key::Up:
        return ImGuiKey_UpArrow;
    case Key::Down:
        return ImGuiKey_DownArrow;
    case Key::Page_up:
        return ImGuiKey_PageUp;
    case Key::Page_down:
        return ImGuiKey_PageDown;
    case Key::Home:
        return ImGuiKey_Home;
    case Key::End:
        return ImGuiKey_End;
    case Key::Insert:
        return ImGuiKey_Insert;
    case Key::Delete:
        return ImGuiKey_Delete;
    case Key::Backspace:
        return ImGuiKey_Backspace;
    case Key::Space:
        return ImGuiKey_Space;
    case Key::Enter:
        return ImGuiKey_Enter;
    case Key::Escape:
        return ImGuiKey_Escape;
    case Key::Apostrophe:
        return ImGuiKey_Apostrophe;
    case Key::Comma:
        return ImGuiKey_Comma;
    case Key::Minus:
        return ImGuiKey_Minus;
    case Key::Period:
        return ImGuiKey_Period;
    case Key::Slash:
        return ImGuiKey_Slash;
    case Key::Semicolon:
        return ImGuiKey_Semicolon;
    case Key::Equal:
        return ImGuiKey_Equal;
    case Key::Left_bracket:
        return ImGuiKey_LeftBracket;
    case Key::Backslash:
        return ImGuiKey_Backslash;
    case Key::Right_bracket:
        return ImGuiKey_RightBracket;
    case Key::Grave_accent:
        return ImGuiKey_GraveAccent;
    case Key::Caps_lock:
        return ImGuiKey_CapsLock;
    case Key::Scroll_lock:
        return ImGuiKey_ScrollLock;
    case Key::Num_lock:
        return ImGuiKey_NumLock;
    case Key::Print_screen:
        return ImGuiKey_PrintScreen;
    case Key::Pause:
        return ImGuiKey_Pause;
    case Key::Kp_0:
        return ImGuiKey_Keypad0;
    case Key::Kp_1:
        return ImGuiKey_Keypad1;
    case Key::Kp_2:
        return ImGuiKey_Keypad2;
    case Key::Kp_3:
        return ImGuiKey_Keypad3;
    case Key::Kp_4:
        return ImGuiKey_Keypad4;
    case Key::Kp_5:
        return ImGuiKey_Keypad5;
    case Key::Kp_6:
        return ImGuiKey_Keypad6;
    case Key::Kp_7:
        return ImGuiKey_Keypad7;
    case Key::Kp_8:
        return ImGuiKey_Keypad8;
    case Key::Kp_9:
        return ImGuiKey_Keypad9;
    case Key::Kp_decimal:
        return ImGuiKey_KeypadDecimal;
    case Key::Kp_divide:
        return ImGuiKey_KeypadDivide;
    case Key::Kp_multiply:
        return ImGuiKey_KeypadMultiply;
    case Key::Kp_subtract:
        return ImGuiKey_KeypadSubtract;
    case Key::Kp_add:
        return ImGuiKey_KeypadAdd;
    case Key::Kp_enter:
        return ImGuiKey_KeypadEnter;
    case Key::Kp_equal:
        return ImGuiKey_KeypadEqual;
    case Key::Left_shift:
        return ImGuiKey_LeftShift;
    case Key::Left_control:
        return ImGuiKey_LeftCtrl;
    case Key::Left_alt:
        return ImGuiKey_LeftAlt;
    case Key::Left_super:
        return ImGuiKey_LeftSuper;
    case Key::Right_shift:
        return ImGuiKey_RightShift;
    case Key::Right_control:
        return ImGuiKey_RightCtrl;
    case Key::Right_alt:
        return ImGuiKey_RightAlt;
    case Key::Right_super:
        return ImGuiKey_RightSuper;
    case Key::Menu:
        return ImGuiKey_Menu;
    case Key::Zero:
        return ImGuiKey_0;
    case Key::One:
        return ImGuiKey_1;
    case Key::Two:
        return ImGuiKey_2;
    case Key::Three:
        return ImGuiKey_3;
    case Key::Four:
        return ImGuiKey_4;
    case Key::Five:
        return ImGuiKey_5;
    case Key::Six:
        return ImGuiKey_6;
    case Key::Seven:
        return ImGuiKey_7;
    case Key::Eight:
        return ImGuiKey_8;
    case Key::Nine:
        return ImGuiKey_9;
    case Key::A:
        return ImGuiKey_A;
    case Key::B:
        return ImGuiKey_B;
    case Key::C:
        return ImGuiKey_C;
    case Key::D:
        return ImGuiKey_D;
    case Key::E:
        return ImGuiKey_E;
    case Key::F:
        return ImGuiKey_F;
    case Key::G:
        return ImGuiKey_G;
    case Key::H:
        return ImGuiKey_H;
    case Key::I:
        return ImGuiKey_I;
    case Key::J:
        return ImGuiKey_J;
    case Key::K:
        return ImGuiKey_K;
    case Key::L:
        return ImGuiKey_L;
    case Key::M:
        return ImGuiKey_M;
    case Key::N:
        return ImGuiKey_N;
    case Key::O:
        return ImGuiKey_O;
    case Key::P:
        return ImGuiKey_P;
    case Key::Q:
        return ImGuiKey_Q;
    case Key::R:
        return ImGuiKey_R;
    case Key::S:
        return ImGuiKey_S;
    case Key::T:
        return ImGuiKey_T;
    case Key::U:
        return ImGuiKey_U;
    case Key::V:
        return ImGuiKey_V;
    case Key::W:
        return ImGuiKey_W;
    case Key::X:
        return ImGuiKey_X;
    case Key::Y:
        return ImGuiKey_Y;
    case Key::Z:
        return ImGuiKey_Z;
    case Key::F1:
        return ImGuiKey_F1;
    case Key::F2:
        return ImGuiKey_F2;
    case Key::F3:
        return ImGuiKey_F3;
    case Key::F4:
        return ImGuiKey_F4;
    case Key::F5:
        return ImGuiKey_F5;
    case Key::F6:
        return ImGuiKey_F6;
    case Key::F7:
        return ImGuiKey_F7;
    case Key::F8:
        return ImGuiKey_F8;
    case Key::F9:
        return ImGuiKey_F9;
    case Key::F10:
        return ImGuiKey_F10;
    case Key::F11:
        return ImGuiKey_F11;
    case Key::F12:
        return ImGuiKey_F12;
    case Key::F13:
        return ImGuiKey_F13;
    case Key::F14:
        return ImGuiKey_F14;
    case Key::F15:
        return ImGuiKey_F15;
    case Key::F16:
        return ImGuiKey_F16;
    case Key::F17:
        return ImGuiKey_F17;
    case Key::F18:
        return ImGuiKey_F18;
    case Key::F19:
        return ImGuiKey_F19;
    case Key::F20:
        return ImGuiKey_F20;
    case Key::F21:
        return ImGuiKey_F21;
    case Key::F22:
        return ImGuiKey_F22;
    case Key::F23:
        return ImGuiKey_F23;
    case Key::F24:
        return ImGuiKey_F24;
    default:
        return ImGuiKey_None;
    }
}

Key Input::imGuiKeyToKey(ImGuiKey key) {
    switch (key) {
    case ImGuiKey_Tab:
        return Key::Tab;
    case ImGuiKey_LeftArrow:
        return Key::Left;
    case ImGuiKey_RightArrow:
        return Key::Right;
    case ImGuiKey_UpArrow:
        return Key::Up;
    case ImGuiKey_DownArrow:
        return Key::Down;
    case ImGuiKey_PageUp:
        return Key::Page_up;
    case ImGuiKey_PageDown:
        return Key::Page_down;
    case ImGuiKey_Home:
        return Key::Home;
    case ImGuiKey_End:
        return Key::End;
    case ImGuiKey_Insert:
        return Key::Insert;
    case ImGuiKey_Delete:
        return Key::Delete;
    case ImGuiKey_Backspace:
        return Key::Backspace;
    case ImGuiKey_Space:
        return Key::Space;
    case ImGuiKey_Enter:
        return Key::Enter;
    case ImGuiKey_Escape:
        return Key::Escape;
    case ImGuiKey_Apostrophe:
        return Key::Apostrophe;
    case ImGuiKey_Comma:
        return Key::Comma;
    case ImGuiKey_Minus:
        return Key::Minus;
    case ImGuiKey_Period:
        return Key::Period;
    case ImGuiKey_Slash:
        return Key::Slash;
    case ImGuiKey_Semicolon:
        return Key::Semicolon;
    case ImGuiKey_Equal:
        return Key::Equal;
    case ImGuiKey_LeftBracket:
        return Key::Left_bracket;
    case ImGuiKey_Backslash:
        return Key::Backslash;
    case ImGuiKey_RightBracket:
        return Key::Right_bracket;
    case ImGuiKey_GraveAccent:
        return Key::Grave_accent;
    case ImGuiKey_CapsLock:
        return Key::Caps_lock;
    case ImGuiKey_ScrollLock:
        return Key::Scroll_lock;
    case ImGuiKey_NumLock:
        return Key::Num_lock;
    case ImGuiKey_PrintScreen:
        return Key::Print_screen;
    case ImGuiKey_Pause:
        return Key::Pause;
    case ImGuiKey_Keypad0:
        return Key::Kp_0;
    case ImGuiKey_Keypad1:
        return Key::Kp_1;
    case ImGuiKey_Keypad2:
        return Key::Kp_2;
    case ImGuiKey_Keypad3:
        return Key::Kp_3;
    case ImGuiKey_Keypad4:
        return Key::Kp_4;
    case ImGuiKey_Keypad5:
        return Key::Kp_5;
    case ImGuiKey_Keypad6:
        return Key::Kp_6;
    case ImGuiKey_Keypad7:
        return Key::Kp_7;
    case ImGuiKey_Keypad8:
        return Key::Kp_8;
    case ImGuiKey_Keypad9:
        return Key::Kp_9;
    case ImGuiKey_KeypadDecimal:
        return Key::Kp_decimal;
    case ImGuiKey_KeypadDivide:
        return Key::Kp_divide;
    case ImGuiKey_KeypadMultiply:
        return Key::Kp_multiply;
    case ImGuiKey_KeypadSubtract:
        return Key::Kp_subtract;
    case ImGuiKey_KeypadAdd:
        return Key::Kp_add;
    case ImGuiKey_KeypadEnter:
        return Key::Kp_enter;
    case ImGuiKey_KeypadEqual:
        return Key::Kp_equal;
    case ImGuiKey_LeftShift:
        return Key::Left_shift;
    case ImGuiKey_LeftCtrl:
        return Key::Left_control;
    case ImGuiKey_LeftAlt:
        return Key::Left_alt;
    case ImGuiKey_LeftSuper:
        return Key::Left_super;
    case ImGuiKey_RightShift:
        return Key::Right_shift;
    case ImGuiKey_RightCtrl:
        return Key::Right_control;
    case ImGuiKey_RightAlt:
        return Key::Right_alt;
    case ImGuiKey_RightSuper:
        return Key::Right_super;
    case ImGuiKey_Menu:
        return Key::Menu;
    case ImGuiKey_0:
        return Key::Zero;
    case ImGuiKey_1:
        return Key::One;
    case ImGuiKey_2:
        return Key::Two;
    case ImGuiKey_3:
        return Key::Three;
    case ImGuiKey_4:
        return Key::Four;
    case ImGuiKey_5:
        return Key::Five;
    case ImGuiKey_6:
        return Key::Six;
    case ImGuiKey_7:
        return Key::Seven;
    case ImGuiKey_8:
        return Key::Eight;
    case ImGuiKey_9:
        return Key::Nine;
    case ImGuiKey_A:
        return Key::A;
    case ImGuiKey_B:
        return Key::B;
    case ImGuiKey_C:
        return Key::C;
    case ImGuiKey_D:
        return Key::D;
    case ImGuiKey_E:
        return Key::E;
    case ImGuiKey_F:
        return Key::F;
    case ImGuiKey_G:
        return Key::G;
    case ImGuiKey_H:
        return Key::H;
    case ImGuiKey_I:
        return Key::I;
    case ImGuiKey_J:
        return Key::J;
    case ImGuiKey_K:
        return Key::K;
    case ImGuiKey_L:
        return Key::L;
    case ImGuiKey_M:
        return Key::M;
    case ImGuiKey_N:
        return Key::N;
    case ImGuiKey_O:
        return Key::O;
    case ImGuiKey_P:
        return Key::P;
    case ImGuiKey_Q:
        return Key::Q;
    case ImGuiKey_R:
        return Key::R;
    case ImGuiKey_S:
        return Key::S;
    case ImGuiKey_T:
        return Key::T;
    case ImGuiKey_U:
        return Key::U;
    case ImGuiKey_V:
        return Key::V;
    case ImGuiKey_W:
        return Key::W;
    case ImGuiKey_X:
        return Key::X;
    case ImGuiKey_Y:
        return Key::Y;
    case ImGuiKey_Z:
        return Key::Z;
    case ImGuiKey_F1:
        return Key::F1;
    case ImGuiKey_F2:
        return Key::F2;
    case ImGuiKey_F3:
        return Key::F3;
    case ImGuiKey_F4:
        return Key::F4;
    case ImGuiKey_F5:
        return Key::F5;
    case ImGuiKey_F6:
        return Key::F6;
    case ImGuiKey_F7:
        return Key::F7;
    case ImGuiKey_F8:
        return Key::F8;
    case ImGuiKey_F9:
        return Key::F9;
    case ImGuiKey_F10:
        return Key::F10;
    case ImGuiKey_F11:
        return Key::F11;
    case ImGuiKey_F12:
        return Key::F12;
    case ImGuiKey_F13:
        return Key::F13;
    case ImGuiKey_F14:
        return Key::F14;
    case ImGuiKey_F15:
        return Key::F15;
    case ImGuiKey_F16:
        return Key::F16;
    case ImGuiKey_F17:
        return Key::F17;
    case ImGuiKey_F18:
        return Key::F18;
    case ImGuiKey_F19:
        return Key::F19;
    case ImGuiKey_F20:
        return Key::F20;
    case ImGuiKey_F21:
        return Key::F21;
    case ImGuiKey_F22:
        return Key::F22;
    case ImGuiKey_F23:
        return Key::F23;
    case ImGuiKey_F24:
        return Key::F24;
    default:
        return Key::Unknown;
    }
}

std::vector<Input*> Input::s_inputs;

Input::Input() {
    s_inputs.push_back(this);
}

Input::~Input() {
    if (s_inputs.empty()) return;
    std::erase(s_inputs, this);
}

void Input::customCharCallback(GLFWwindow* window, unsigned int codepoint) {
#ifdef DSDAPP_DEBUG
    ImGuiIO& io = ImGui::GetIO();
    io.AddInputCharacter(codepoint);
#endif
}

void Input::scrollCallback(GLFWwindow* window, double xoffset, double yoffset) {
    for (Input* ptr : s_inputs) {
        ptr->m_scrollPosition += glm::vec2(xoffset, yoffset);
    }

#ifdef DSDAPP_DEBUG
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseWheelEvent(xoffset, yoffset);
#endif
}

void Input::keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods) {
    for (Input* ptr : s_inputs) {
        if (action == GLFW_PRESS || action == GLFW_RELEASE) {
            ButtonState& state = ptr->m_keys[key];
            state.m_down = (action == GLFW_PRESS);
            if (state.m_down)
                state.m_framePressed = ptr->m_inputFrame;
            else
                state.m_frameReleased = ptr->m_inputFrame;
        }

        ptr->m_events.push_back({(Key)key, action != GLFW_RELEASE});
    }

#ifdef DSDAPP_DEBUG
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

    ImGuiKey imgui_key = keyToImGuiKey((Key)key);
    io.AddKeyEvent(imgui_key, (action == GLFW_PRESS));
    io.SetKeyEventNativeData(imgui_key, key, scancode); // To support legacy indexing (<1.87 user code)
#endif
}

void Input::mouseCallback(GLFWwindow* window, double x, double y) {
    static bool first = true;
    for (Input* ptr : s_inputs) {
        ptr->m_mousePosition.x = x;
        ptr->m_mousePosition.y = y;

        if (first) {
            ptr->m_lastMousePosition = ptr->m_mousePosition;
        }
    }
    first = false;

#ifdef DSDAPP_DEBUG
    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent((float)x, (float)y);
#endif
}

void Input::buttonCallback(GLFWwindow* window, int button, int action, int mods) {
    for (Input* ptr : s_inputs) {
        ButtonState& state = ptr->m_mouseButtons[button];
        state.m_down = action;
        if (state.m_down)
            state.m_framePressed = ptr->m_inputFrame;
        else
            state.m_frameReleased = ptr->m_inputFrame;

        ptr->m_events.push_back({(MouseButton)button, state.m_down});
    }

#ifdef DSDAPP_DEBUG
    ImGuiIO& io = ImGui::GetIO();
    io.AddMouseButtonEvent(button, action == GLFW_PRESS);
#endif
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