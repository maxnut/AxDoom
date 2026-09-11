#pragma once

#include "doom_forward_pass.hpp"
#include "doom_transparency_pass.hpp"

class Scene;
class MeshRenderer;

class DoomSceneRenderer {
public:
    DoomSceneRenderer(const std::vector<doom::Mobj*>& mobjs, std::vector<std::shared_ptr<DoomMesh>> meshes, doom::Game* game, Buffer sectorBuffer, Buffer sidedefBuffer);

    void draw(Camera& camera, bool paused);
    void resize(const glm::vec2& size);

    Buffer& getSceneConstants() { return m_sceneConstants; }

private:
    uint32_t getPalette(bool paused);

public:
    std::unique_ptr<DoomForwardPass> m_pass = nullptr;
    std::unique_ptr<DoomTransparencyPass> m_tranPass = nullptr;
    DoomRenderContext m_renderContext;
    std::vector<std::shared_ptr<DoomMesh>> m_meshes;

private:
    nvrhi::GraphicsPipelineHandle m_gPipeline = nullptr;
    nvrhi::BindingSetHandle m_set = nullptr;
    std::shared_ptr<Shader> m_vs = nullptr;
    std::shared_ptr<Shader> m_ps = nullptr;
    doom::Game* m_game = nullptr;
    Buffer m_sceneConstants;
    size_t m_firstTranIndex = 0;
    size_t m_totalTran = 0;
};