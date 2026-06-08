#pragma once

#include "doom/game.hpp"
#include "engine/render/buffer.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/shader.hpp"
#include "mobj_component.hpp"
#include "nvrhi/nvrhi.h"

#include <memory>

struct alignas(16) InstanceData {
    glm::mat4x4 m_model;
    uint32_t m_textureIndex = 0;
};

struct MobjData {
    MobjComponent* m_comp;
    uint64_t m_previousIdx = 0;
};

class InstanceGroup {
public:
    InstanceGroup(Buffer sceneConstants, doom::Game* game, nvrhi::BindingSetHandle sceneSet);

    void draw(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state);

public:
    std::vector<MobjData> m_mobjs;
    
    static constexpr size_t INSTANCE_SIZE = 1<<14;

private:
    nvrhi::BindingSetHandle m_bindingSet = nullptr;
    nvrhi::BindingSetHandle m_sceneBindingSet = nullptr;
    nvrhi::GraphicsPipelineHandle m_pipeline;
    Buffer m_instanceBuffer;
    std::vector<InstanceData> m_instances;

    static std::shared_ptr<Mesh> s_mesh;
    static std::shared_ptr<Shader> s_vs;
    static std::shared_ptr<Shader> s_ps;
    static nvrhi::DescriptorTableHandle s_textureTable;
    static uint64_t s_textureTableHash;
    static nvrhi::BindingLayoutHandle s_bindingLayout;
};