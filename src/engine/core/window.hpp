#pragma once

#include "input.hpp"
#include <glm/ext/vector_float2.hpp>

enum CursorMode {
    Visible = 0x00034001,
    Hidden = 0x00034002,
    Disabled = 0x00034003,
    Captured = 0x00034004
};

class GLFWwindow;

class Window {
public:
    virtual ~Window();

    GLFWwindow* getHandle();
    Input& getInput();

    bool shouldClose();
    void close();
    void pollEvents();

    glm::vec2 getResolution();
    void setResolution(glm::vec2 resolution);

    void setCursorMode(CursorMode mode);
    CursorMode getCursorMode() const;

    bool isFullscreen() const;
    void setFullscreen(bool fullscreen);

    void setTitle(const char* name);

protected:
    Window() = default;

protected:
    GLFWwindow* m_handle = nullptr;
    Input m_input;
};