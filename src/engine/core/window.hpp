#pragma once

#include "events.hpp"
#include "input.hpp"

enum CursorMode { Visible = 0x00034001, Hidden = 0x00034002, Disabled = 0x00034003, Captured = 0x00034004 };

class GLFWwindow;
class Window;

class InputHandle {
public:
    InputHandle() = default;
    InputHandle(Window& window, Input& input)
        : m_window(&window)
        , m_input(&input) {}

    ~InputHandle() { detach(); }

    InputHandle(const InputHandle&) = delete;
    InputHandle& operator=(const InputHandle&) = delete;

    InputHandle(InputHandle&& o) noexcept
        : m_input(o.m_input)
        , m_window(o.m_window) {
        o.m_input = nullptr;
        o.m_window = nullptr;
    }
    InputHandle& operator=(InputHandle&& o) noexcept {
        if (this != &o) {
            detach();
            m_window = o.m_window;
            m_input = o.m_input;
            o.m_window = nullptr;
            o.m_input = nullptr;
        }
        return *this;
    }

    void detach();

private:
    Input* m_input = nullptr;
    Window* m_window = nullptr;
};

class Window {
public:
    virtual ~Window();

    GLFWwindow* getHandle();
    Input& getInput();

    bool shouldClose();
    void close();
    void pollEvents();

    glm::ivec2 getSize();
    void setSize(glm::ivec2 resolution);

    void setCursorMode(CursorMode mode);
    CursorMode getCursorMode() const;

    bool isFullscreen() const;
    void setFullscreen(bool fullscreen);

    void setTitle(const char* name);

    [[nodiscard]] InputHandle attachInput(Input& input);
    void detachInput(Input& input);

protected:
    Window() = default;

    static void scrollCallback(GLFWwindow* window, double xoffset, double yoffset);
    static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
    static void mouseCallback(GLFWwindow* window, double x, double y);
    static void customCharCallback(GLFWwindow* window, unsigned int codepoint);
    static void buttonCallback(GLFWwindow* window, int button, int action, int mods);

protected:
    GLFWwindow* m_handle = nullptr;
    Input m_input;

    std::vector<Input*> m_inputs;
    std::vector<Subscription> m_subscriptions;
    
    InputHandle m_inputHandle;
};