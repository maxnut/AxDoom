#pragma once

#include "engine/render/buffer.hpp"
#include "engine/render/mesh.hpp"
#include "shaders.hpp"

namespace doom {
class Game;
class Mobj;
};

struct MobjData {
    doom::Mobj* m_mobj = nullptr;
    float m_cachedYOffset = 0.f;
};

class SpriteGPUData;

class InstanceGroup {
public:
    InstanceGroup(Buffer sectorBuffer, doom::Game* game, nvrhi::BindingSetHandle sceneSet, bool fuzz);
    InstanceGroup& operator=(const InstanceGroup& a) = default;

    void draw(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state);
    void resize();

private:
    void updateInstance(doom::Mobj* mobj, InstanceData& instance);

public:
    std::vector<MobjData> m_mobjs;
    std::vector<InstanceData> m_instances;

    static constexpr size_t INSTANCE_SIZE = 1 << 17;

private:
    nvrhi::BindingSetHandle m_bindingSet = nullptr;
    nvrhi::BindingSetHandle m_fuzzySet = nullptr;
    nvrhi::BindingSetHandle m_sceneBindingSet = nullptr;
    nvrhi::BindingLayoutHandle m_bindingLayout = nullptr;
    nvrhi::BindingLayoutHandle m_fuzzyLayout = nullptr;
    nvrhi::GraphicsPipelineHandle m_pipeline = nullptr;
    nvrhi::GraphicsPipelineHandle m_fuzzyPipeline = nullptr;
    Mesh m_mesh;
    Buffer m_instanceBuffer;
    bool m_fuzz = false;
    
    const SpriteGPUData* m_spriteGPUData = nullptr;
};