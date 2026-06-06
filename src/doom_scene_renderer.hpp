#pragma once

#include "ankerl/unordered_dense.h"
#include "engine/render/render_graph.hpp"
#include "engine/world/render_scene.hpp"
#include "glm/vec2.hpp"
#include "nvrhi/nvrhi.h"

class Scene;
class MeshRenderer;
class DoomLayer;

class DoomSceneRenderer {
public:
    DoomSceneRenderer(Scene& scene, DoomLayer& doomLayer);

    void draw();
    void resize(const glm::vec2& size);

    const nvrhi::TextureHandle getOutput() const { return m_out; }

private:
    nvrhi::TextureHandle m_out = nullptr;
    nvrhi::FramebufferHandle m_fb = nullptr;
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    RenderScene m_renderScene;
    RenderGraph m_renderGraph;
    Scene& m_scene;
    DoomLayer& m_doomLayer;

    ankerl::unordered_dense::set<MeshRenderer*> m_meshRenderers;
};