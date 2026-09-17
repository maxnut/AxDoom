#pragma once

#include "engine/render/buffer.hpp"
#include "engine/render/mesh.hpp"
#include "shaders.hpp"

namespace doom {
class Game;
class Mobj;
};

struct MobjData {
    void updateTexture(InstanceData& instance);

    doom::Mobj* m_mobj = nullptr;
    float m_cachedYOffset = 0.f;
};

class InstanceGroup {
public:
    InstanceGroup(Buffer sectorBuffer, doom::Game* game, nvrhi::BindingSetHandle sceneSet);

    void draw(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state);
    void resize();

public:
    std::vector<MobjData> m_mobjs;
    std::vector<InstanceData> m_instances;
    
    static constexpr size_t INSTANCE_SIZE = 1<<15;

private:
    nvrhi::BindingSetHandle m_bindingSet = nullptr;
    nvrhi::BindingSetHandle m_sceneBindingSet = nullptr;
    nvrhi::GraphicsPipelineHandle m_pipeline;
    Buffer m_instanceBuffer;

    static std::shared_ptr<Mesh> s_mesh;
    static nvrhi::BindingLayoutHandle s_bindingLayout;
};