#pragma once

#include "doom_forward_pass.hpp"
#include "glm/vec2.hpp"
#include "nvrhi/nvrhi.h"

class Scene;
class MeshRenderer;

class DoomSceneRenderer {
public:
    DoomSceneRenderer(const std::vector<doom::Mobj*>& mobjs, std::vector<std::shared_ptr<DoomMesh>> meshes, doom::Game* game, Buffer sectorBuffer, Buffer sidedefBuffer);

    void draw(Camera& camera, bool paused);
    void resize(const glm::vec2& size);

    Buffer& getSceneConstants() { return m_sceneConstants; }

private:
    uint32_t getPalette();

public:
    std::unique_ptr<DoomForwardPass> m_pass = nullptr;
    DoomRenderContext m_renderContext;

private:
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    doom::Game* m_game = nullptr;
    Buffer m_sceneConstants;
};