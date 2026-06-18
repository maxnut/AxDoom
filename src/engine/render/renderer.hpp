#pragma once

#include "engine/core/device_manager.hpp"
#include "engine/core/asset_manager.hpp"
#include "glm/vec2.hpp"
#include "imgui_nvrhi.hpp"
#include "nvrhi/nvrhi.h"
#include <functional>

enum class VsyncMode {
    Enabled,
    Adaptive,
    Mailbox,
    Disabled
};

class Renderer {
public:
    Renderer(DeviceManager* deviceManager, AssetManager* assetManager);
    virtual ~Renderer();

    virtual void beginFrame();
    virtual void endFrame();
    virtual void setVsyncMode(VsyncMode mode) { m_vsyncMode = mode; }

    virtual nvrhi::FramebufferHandle getFramebuffer() = 0;
    VsyncMode getVsyncMode() const { return m_vsyncMode; }

    void addResizeCallback(std::function<void(glm::vec2)> callback) {
        m_onResizeCallbacks.push_back(callback);
    }

protected:
    void resizeInternal(glm::vec2 size);

protected:
    std::vector<std::function<void(glm::vec2)>> m_onResizeCallbacks;
    ImGuiNVRHI m_imgui;
    bool m_imguiFrameOpened = false;
    VsyncMode m_vsyncMode = VsyncMode::Disabled;

private:
    DeviceManager* m_deviceManager = nullptr;

friend class App;
};