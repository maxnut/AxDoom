#pragma once

#include "doom/game.hpp"
#include "engine/render/buffer.hpp"
#include "engine/render/mesh.hpp"
#include "nvrhi/nvrhi.h"

#include <memory>

struct alignas(16) InstanceData {
    glm::vec3 m_position;
    float m_pad;
    glm::vec2 m_size;
    uint32_t m_textureIndex = 0;
    uint32_t m_sectorIndex = 0;
    bool m_flip = false;
};

static_assert(offsetof(InstanceData, m_size) == 16);
static_assert(offsetof(InstanceData, m_textureIndex) == 24);
static_assert(offsetof(InstanceData, m_sectorIndex) == 28);
static_assert(offsetof(InstanceData, m_flip) == 32);
static_assert(sizeof(InstanceData) == 48);

struct MobjData {
    void updateTexture(InstanceData& instance);

    doom::Mobj* m_mobj = nullptr;
    doom::Spritenum m_prevNum = doom::DOOM_NUMSPRITES;
    int m_prevFrame = -1;
};

class InstanceGroup {
public:
    InstanceGroup(Buffer sectorBuffer, doom::Game* game, nvrhi::BindingSetHandle sceneSet);

    void draw(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state);

    static void clearStaticData();

public:
    std::vector<MobjData> m_mobjs;
    std::vector<InstanceData> m_instances;
    
    static constexpr size_t INSTANCE_SIZE = 1<<14;

private:
    nvrhi::BindingSetHandle m_bindingSet = nullptr;
    nvrhi::BindingSetHandle m_sceneBindingSet = nullptr;
    nvrhi::GraphicsPipelineHandle m_pipeline;
    Buffer m_instanceBuffer;

    static std::shared_ptr<Mesh> s_mesh;
    static nvrhi::DescriptorTableHandle s_textureTable;
    static uint64_t s_textureTableHash;
    static nvrhi::BindingLayoutHandle s_bindingLayout;
};