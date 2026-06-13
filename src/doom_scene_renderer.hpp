#pragma once

#include "ankerl/unordered_dense.h"
#include "doom_forward_pass.hpp"
#include "engine/render/render_graph.hpp"
#include "engine/world/render_scene.hpp"
#include "glm/vec2.hpp"
#include "instance_group.hpp"
#include "nvrhi/nvrhi.h"

class Scene;
class MeshRenderer;
class DoomLayer;

struct alignas(16) SceneConstants {
    glm::mat4x4 m_view;
    glm::mat4x4 m_projection;
    glm::vec3 m_right;
    uint32_t m_palette = 0;
};

static_assert(sizeof(SceneConstants) == 144);
static_assert(offsetof(SceneConstants, m_right) == 128);
static_assert(offsetof(SceneConstants, m_palette) == 140);

class DoomSceneRenderer {
public:
    DoomSceneRenderer(Scene& scene, DoomLayer& doomLayer);

    void draw();
    void resize(const glm::vec2& size);

    const nvrhi::TextureHandle getOutput() const { return m_out; }
    Buffer& getSceneConstants() { return m_sceneConstants; }

public:
    DoomForwardPass* m_pass;

private:
    nvrhi::TextureHandle m_out = nullptr;
    nvrhi::FramebufferHandle m_fb = nullptr;
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    RenderScene m_renderScene;
    RenderGraph m_renderGraph;
    Buffer m_sceneConstants;
    Scene& m_scene;
    DoomLayer& m_doomLayer;

    ankerl::unordered_dense::set<MeshRenderer*> m_meshRenderers;
};