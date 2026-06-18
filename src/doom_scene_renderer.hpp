#pragma once

#include "doom_forward_pass.hpp"
#include "glm/vec2.hpp"
#include "nvrhi/nvrhi.h"

class Scene;
class MeshRenderer;
class DoomLayer;

class DoomSceneRenderer {
public:
    DoomSceneRenderer(std::vector<std::shared_ptr<DoomMesh>> meshes, DoomLayer& doomLayer);

    void draw(Camera& camera);
    void resize(const glm::vec2& size);

    const nvrhi::TextureHandle getOutput() const { return m_out; }
    Buffer& getSceneConstants() { return m_sceneConstants; }

public:
    std::unique_ptr<DoomForwardPass> m_pass = nullptr;

private:
    nvrhi::TextureHandle m_out = nullptr;
    nvrhi::FramebufferHandle m_fb = nullptr;
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    DoomRenderContext m_renderContext;
    Buffer m_sceneConstants;
    DoomLayer& m_doomLayer;
};