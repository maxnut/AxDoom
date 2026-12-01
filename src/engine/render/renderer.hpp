#pragma once

#include "engine/core/device_manager.hpp"
#include "engine/core/asset_manager.hpp"
#include "engine/core/frame_context.hpp"
#include "events.hpp"
#include "imgui_nvrhi.hpp"
#include "stretch.hpp"
#include <random>

class Renderer {
public:
    Renderer(DeviceManager* deviceManager, AssetManager* assetManager);
    virtual ~Renderer();

    virtual bool beginFrame();
    virtual void endFrame(const FrameContext& ctx);
    virtual nvrhi::FramebufferHandle getSwapchainFramebuffer() = 0;

    void drawGameplayFramebuffer(const FrameContext& ctx);
    void drawFullScreenQuad(nvrhi::GraphicsState& state);
    void startWipe();
    void changeViewHeight(bool fullheight);

    nvrhi::FramebufferHandle getFramebuffer() { return m_gameplayFramebuffer; }
    Stretch& getStretch() { return m_stretch; }

    bool isTallScreen() const { return m_tallScreen; }
    uint32_t getRatioMultiplier() const { return m_ratioMultiplier; }
    uint32_t getRatioScale() const { return m_ratioScale; }
    int getWideWidth() const { return m_wideWidth; }
    int getWideHeight() const { return m_wideHeight; }
    int getViewWidth() const { return m_viewWidth; }
    int getViewHeight() const { return m_viewHeight; }
    int getPspriteOffset() const { return m_pspriteOffset; }
    float getRenderRatio() const { return m_renderRatio; }
    bool isWiping() const { return m_wiping; }

protected:
    void resizeInternal(glm::ivec2 size);

private:
    void gameplayResize(glm::ivec2 size, DeviceManager* dm);
    void createGameplayFramebuffer(glm::ivec2 size, DeviceManager* dm);

    bool doWipe(float dt);

protected:
    ImGuiNVRHI m_imgui;
    bool m_imguiFrameOpened = false;

    bool m_tallScreen = false;
    uint32_t m_ratioMultiplier = 0, m_ratioScale = 0;
    int m_wideWidth = 0, m_wideHeight = 0;
    int m_viewHeight = 0, m_viewWidth = 0;
    int m_pspriteOffset = 0;
    float m_renderRatio = 0.f;
    bool m_gameplayResize = false;
    std::vector<Subscription> m_subscriptions;

private:
    static constexpr size_t COLUMNS = 320;

    DeviceManager* m_deviceManager = nullptr;
    Stretch m_stretch{*this};
    nvrhi::FramebufferHandle m_gameplayFramebuffer = nullptr;
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::GraphicsPipelineHandle m_gWipePipeline = nullptr;
    nvrhi::BindingLayoutHandle m_layout = nullptr;
    nvrhi::BindingLayoutHandle m_wipeLayout = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    nvrhi::BindingSetHandle m_wipeSet = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    std::shared_ptr<Shader> m_wipeVs = nullptr;
    std::shared_ptr<Shader> m_wipePs = nullptr;
    nvrhi::TextureHandle m_out = nullptr, m_wipeOld = nullptr, m_wipeNew = nullptr;
    nvrhi::BufferHandle m_quadVertexBuffer = nullptr, m_quadIndexBuffer = nullptr;
    Buffer m_columnBuffer;
    std::array<float, COLUMNS> m_columns;
    bool m_wiping = false;
    bool m_copied = false;
    std::mt19937 m_rng{std::random_device{}()};

    friend class App;
};