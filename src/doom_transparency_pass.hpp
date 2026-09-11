#pragma once

#include "doom_render_context.hpp"
#include "engine/render/buffer.hpp"

class DoomTransparencyPass {
public:
    DoomTransparencyPass(Buffer sceneConstants, Buffer sectorBuffer, Buffer sidedefBuffer);

    void draw(const DoomRenderContext& ctx, std::span<std::shared_ptr<DoomMesh>> meshes);
    void resize(glm::vec2 resolution, nvrhi::TextureHandle depth);

    nvrhi::FramebufferHandle getFramebuffer() { return m_framebuffer; }
    nvrhi::TextureHandle getAccum() { return m_accum; }
    nvrhi::TextureHandle getReveal() { return m_reveal; }

private:
    void createBindingSets();
    void createPipelines();

private:
    nvrhi::TextureHandle m_accum = nullptr;
    nvrhi::TextureHandle m_reveal = nullptr;
    nvrhi::FramebufferHandle m_framebuffer = nullptr;

    nvrhi::BindingSetHandle m_sceneBindingSet = nullptr;
    nvrhi::GraphicsPipelineHandle m_pipeline = nullptr;
    Buffer m_sceneConstants;
    Buffer m_sectorBuffer;
    Buffer m_sidedefBuffer;

    bool m_emptyClear = false;
};