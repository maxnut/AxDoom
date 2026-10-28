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

class InstanceGroup {
public:
    InstanceGroup(Buffer sectorBuffer, doom::Game* game, nvrhi::BindingSetHandle sceneSet, bool fuzz);

    void draw(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state);
    void resize();

private:
    static void flattenSpriteDefs(doom::Game& game);
    static void flattenSpriteData();

    void updateInstance(doom::Mobj* mobj, InstanceData& instance);

public:
    std::vector<MobjData> m_mobjs;
    std::vector<InstanceData> m_instances;
    
    static constexpr size_t INSTANCE_SIZE = 1<<17;

private:
    nvrhi::BindingSetHandle m_bindingSet = nullptr;
    nvrhi::BindingSetHandle m_fuzzySet = nullptr;
    nvrhi::BindingSetHandle m_sceneBindingSet = nullptr;
    nvrhi::GraphicsPipelineHandle m_pipeline = nullptr;
    nvrhi::GraphicsPipelineHandle m_fuzzyPipeline = nullptr;
    Buffer m_instanceBuffer;
    bool m_fuzz = false;

    static std::shared_ptr<Mesh> s_mesh;
    static nvrhi::BindingLayoutHandle s_bindingLayout;
    static nvrhi::BindingLayoutHandle s_fuzzyLayout;
    static Buffer s_spriteDefBuffer;
    static Buffer s_spriteDataBuffer;
    static std::vector<size_t> s_spriteRanges;
};