#pragma once

#include "engine/render/render_pass.hpp"
#include "nvrhi/nvrhi.h"

class DoomForwardPass : public RenderPass {
public:
    DoomForwardPass(DeviceManager* deviceManager);

    void draw(const RenderContext& ctx) override;
    void compile(glm::vec2 resolution) override;

    nvrhi::FramebufferHandle getFramebuffer() { return m_framebuffer; }
    nvrhi::TextureHandle getOutput() { return m_out; }

private:
    nvrhi::TextureHandle m_out = nullptr;
    nvrhi::TextureHandle m_depth = nullptr;
    nvrhi::FramebufferHandle m_framebuffer = nullptr;

    nvrhi::BindingSetHandle m_sceneBindingSet = nullptr;
    Buffer m_sceneConstants;
    PipelineCache m_pipelineCache;
};