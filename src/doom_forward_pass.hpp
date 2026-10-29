#pragma once

#include "doom_render_context.hpp"
#include "events.hpp"
#include "instance_group.hpp"

struct PspInterpolate {
    int x1 = 0;
    int x1_prev = 0;
    int texturemid = 0;
    int texturemid_prev = 0;
    int lump = 0;
};
class DoomForwardPass {
public:
    DoomForwardPass(const std::vector<doom::Mobj*>& mobjs,
                    doom::Game* game,
                    Buffer sceneConstants,
                    Buffer sectorBuffer,
                    Buffer sidedefBuffer);
    ~DoomForwardPass();

    void draw(const DoomRenderContext& ctx, std::span<std::shared_ptr<DoomMesh>> meshes);
    void resize(glm::vec2 resolution);

    nvrhi::FramebufferHandle getFramebuffer() { return m_framebuffer; }
    nvrhi::TextureHandle getOutput() { return m_out; }
    nvrhi::TextureHandle getDepth() { return m_depth; }

    InstanceGroup& getDynamicGroup() { return m_groups[m_groups.size() - 2]; }
    InstanceGroup& getFuzzGroup() { return m_groups[m_groups.size() - 1]; }

private:
    void createBindingSets();
    void createPipelines();
    void createInstanceGroups(const std::vector<doom::Mobj*>& mobjs, doom::Game* game);
    void drawPsprites(nvrhi::ICommandList* cmd, bool paused);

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
    Mesh m_mesh;

    bool m_realFrame = false;
    int m_savedGametic = -1;
    PspInterpolate m_pspInterpolate;

    Subscription m_addMobjSubscription;
    Subscription m_removeMobjSubscription;
};