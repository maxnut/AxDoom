#pragma once

#include "engine/core/device_manager.hpp"
#include "engine/core/asset_manager.hpp"
#include "imgui_nvrhi.hpp"
#include "stretch.hpp"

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
    Stretch& getStretch() { return m_stretch; }

    void addResizeCallback(std::function<void(glm::vec2)> callback) {
        m_onResizeCallbacks.push_back(callback);
    }

    bool isTallScreen() const { return m_tallScreen; }
    uint32_t getRatioMultiplier() const { return m_ratioMultiplier; }
    uint32_t getRatioScale() const { return m_ratioScale; }
    int getWideWidth() const { return m_wideWidth; }
    int getWideHeight() const { return m_wideHeight; }
    int getViewWidth() const { return m_viewWidth; }
    int getViewHeight() const { return m_viewHeight; }
    int getPspriteOffset() const { return m_pspriteOffset; }
    float getRenderRatio() const { return m_renderRatio; }

protected:
    void resizeInternal(glm::vec2 size);

protected:
    std::vector<std::function<void(glm::vec2)>> m_onResizeCallbacks;
    ImGuiNVRHI m_imgui;
    bool m_imguiFrameOpened = false;
    VsyncMode m_vsyncMode = VsyncMode::Disabled;

    bool m_tallScreen = false;
    uint32_t m_ratioMultiplier = 0, m_ratioScale = 0;
    int m_wideWidth = 0, m_wideHeight = 0;
    int m_viewHeight = 0, m_viewWidth = 0;
    int m_pspriteOffset = 0;
    float m_renderRatio = 0.f;

private:
    DeviceManager* m_deviceManager = nullptr;
    Stretch m_stretch{*this};

friend class App;
};