#pragma once

#include "engine/world/camera.hpp"
#include "instance_group.hpp"
#include "nvrhi/nvrhi.h"

struct PspInterpolate {
    int x1 = 0;
    int x1_prev = 0;
    int texturemid = 0;
    int texturemid_prev = 0;
    int lump = 0;
};

struct DoomRenderContext {
    nvrhi::ICommandList* m_cmd = nullptr;
    std::vector<std::shared_ptr<DoomMesh>> m_meshes;
    Camera m_camera;
};

class DoomForwardPass {
public:
    DoomForwardPass(const std::vector<doom::Mobj*>& mobjs, doom::Game* game, Buffer sceneConstants, Buffer sectorBuffer, Buffer sidedefBuffer);
    ~DoomForwardPass();

    void draw(const DoomRenderContext& ctx);
    void resize(glm::vec2 resolution);

    nvrhi::FramebufferHandle getFramebuffer() { return m_framebuffer; }
    nvrhi::TextureHandle getOutput() { return m_out; }

    std::vector<InstanceGroup>& getGroups() { return m_groups; }

private:
    void createBindingSets();
    void createPipelines();
    void createInstanceGroups(const std::vector<doom::Mobj*>& mobjs, doom::Game* game);
    void drawPsprites(nvrhi::ICommandList* cmd);

private:
    nvrhi::TextureHandle m_out = nullptr;
    nvrhi::TextureHandle m_depth = nullptr;
    nvrhi::FramebufferHandle m_framebuffer = nullptr;

    nvrhi::BindingSetHandle m_sceneBindingSet = nullptr;
    nvrhi::BindingSetHandle m_pspriteBindingSet = nullptr;
    nvrhi::GraphicsPipelineHandle m_pipeline = nullptr;
    nvrhi::GraphicsPipelineHandle m_skyPipeline = nullptr;
    nvrhi::GraphicsPipelineHandle m_pspritePipeline = nullptr;
    doom::Game* m_game = nullptr;
    Buffer m_sceneConstants;
    Buffer m_sectorBuffer;
    Buffer m_sidedefBuffer;
    std::vector<InstanceGroup> m_groups;

    bool m_realFrame = false;
    bool m_tallScreen = false;
    int m_savedGametic = -1;
    int m_pspriteOffset = 0;
    PspInterpolate m_pspInterpolate;
    uint32_t m_ratioMultiplier = 0, m_ratioScale = 0;
    int m_wideWidth = 0, m_wideHeight = 0;
};