#include "instance_group.hpp"
#include "BS_thread_pool.hpp"
#include "app.hpp"
#include "engine/render/buffer.hpp"
#include "engine/world/transform.hpp"
#include "shaders.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "doom/game.hpp"

std::shared_ptr<Mesh> InstanceGroup::s_mesh = nullptr;
nvrhi::BindingLayoutHandle InstanceGroup::s_bindingLayout = nullptr;

InstanceGroup::InstanceGroup(Buffer sectorBuffer, doom::Game* game, nvrhi::BindingSetHandle sceneSet)
    : m_sceneBindingSet(sceneSet) {
    auto device = App::get()->getDeviceManager()->getDevice();

    if (!s_mesh) {
        s_mesh = std::make_shared<Mesh>();
        s_mesh->addVertex({{0.f, -1.f, 0.0f}, {0.0f, 1.0f}});
        s_mesh->addVertex({{1.f, -1.f, 0.0f}, {1.0f, 1.0f}});
        s_mesh->addVertex({{1.f, 0.f, 0.0f}, {1.0f, 0.0f}});
        s_mesh->addVertex({{0.f, 0.f, 0.0f}, {0.0f, 0.0f}});
        s_mesh->addIndex(2);
        s_mesh->addIndex(1);
        s_mesh->addIndex(0);
        s_mesh->addIndex(3);
        s_mesh->addIndex(2);
        s_mesh->addIndex(0);
        s_mesh->build(true);
    }

    if (!s_bindingLayout) {
        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.setVisibility(nvrhi::ShaderType::All);
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1));
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(2));
        s_bindingLayout = device->createBindingLayout(layoutDesc);
    }

    auto vs = Shaders::getInstanceVertexShader();
    auto ps = Shaders::getInstancePixelShader();

    nvrhi::InputLayoutHandle inputLayout =
        device->createInputLayout(Vertex::attributes.data(), uint32_t(Vertex::attributes.size()), vs->getHandle());

    nvrhi::GraphicsPipelineDesc pipelineDesc;
    pipelineDesc.setPrimType(nvrhi::PrimitiveType::TriangleList);
    pipelineDesc.renderState.depthStencilState.enableDepthTest();
    pipelineDesc.renderState.depthStencilState.enableDepthWrite();
    pipelineDesc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
    pipelineDesc.setInputLayout(inputLayout).setVertexShader(vs->getHandle()).setPixelShader(ps->getHandle());
    pipelineDesc.addBindingLayout(m_sceneBindingSet->getLayout());
    pipelineDesc.addBindingLayout(s_bindingLayout);
    pipelineDesc.addBindingLayout(WadManager::get()->getSpriteTable()->getLayout());

    nvrhi::FramebufferInfo info;
    info.sampleCount = 1;
    info.sampleQuality = 0;
    info.depthFormat = nvrhi::Format::D32;
    info.addColorFormat(nvrhi::Format::RGBA8_UNORM);
    m_pipeline = device->createGraphicsPipeline(pipelineDesc, info);

    m_instanceBuffer = App::get()->getDeviceManager()->getStructuredBuffer(sizeof(InstanceData), INSTANCE_SIZE);

    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_instanceBuffer.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(2, sectorBuffer.getHandle()));
    m_bindingSet = device->createBindingSet(setDesc, s_bindingLayout);
}

void InstanceGroup::draw(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state) {
    if (m_mobjs.empty()) return;

    cmd->clearState();

    doom::Game* game = m_mobjs.front().m_mobj->getGame();
    glm::vec3 pos = {game->m_viewX.toFloat(), game->m_viewZ.toFloat(), game->m_viewY.toFloat()};

    if (m_instances.size() != m_mobjs.size()) {
        resize();
    } else if (m_mobjs.size() > 15000) {
        const BS::multi_future<void> loopFuture =
            utils::getThreadPool().submit_loop(0, m_mobjs.size(), [&](const size_t i) {
                MobjData& entry = m_mobjs[i];
                InstanceData& data = m_instances[i];
                data.m_position = {entry.m_mobj->x.toFloat(),
                                   entry.m_mobj->z.toFloat() + entry.m_cachedYOffset,
                                   entry.m_mobj->y.toFloat()};
                if (glm::length2(pos - data.m_position) > 5000 * 5000) return;
                uint32_t sIdx = entry.m_mobj->subsector ? entry.m_mobj->subsector->sector->m_sectorIndex : 0;
                data.m_sectorIndex = sIdx;
                entry.updateTexture(data);
            });
        loopFuture.wait();
    } else {
        for (size_t i = 0; i < m_mobjs.size(); i++) {
            MobjData& entry = m_mobjs[i];
            InstanceData& data = m_instances[i];
            data.m_position = {entry.m_mobj->x.toFloat(),
                               entry.m_mobj->z.toFloat() + entry.m_cachedYOffset,
                               entry.m_mobj->y.toFloat()};
            if (glm::length2(pos - data.m_position) > 5000 * 5000) continue;
            uint32_t sIdx = entry.m_mobj->subsector ? entry.m_mobj->subsector->sector->m_sectorIndex : 0;
            data.m_sectorIndex = sIdx;
            entry.updateTexture(data);
        }
    }

    m_instanceBuffer.write(cmd, m_instances.data(), sizeof(InstanceData) * m_instances.size());

    state.pipeline = m_pipeline;
    state.vertexBuffers = {{s_mesh->getVertexBuffer(), 0, 0}};
    state.indexBuffer = {s_mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
    state.bindings = {m_sceneBindingSet, m_bindingSet, WadManager::get()->getSpriteTable()};
    cmd->setGraphicsState(state);

    nvrhi::DrawArguments args;
    args.setVertexCount(6);
    args.setInstanceCount(m_instances.size());
    cmd->drawIndexed(args);
}

void InstanceGroup::resize() {
    m_instances.resize(m_mobjs.size());
    for (size_t i = 0; i < m_mobjs.size(); i++) {
        MobjData& entry = m_mobjs[i];
        InstanceData& data = m_instances[i];
        data.m_position = {
            entry.m_mobj->x.toFloat(), entry.m_mobj->z.toFloat() + entry.m_cachedYOffset, entry.m_mobj->y.toFloat()};
        uint32_t sIdx = entry.m_mobj->subsector ? entry.m_mobj->subsector->sector->m_sectorIndex : 0;
        data.m_sectorIndex = sIdx;
        entry.updateTexture(data);
    }
}

void MobjData::updateTexture(InstanceData& instance) {
    constexpr int FF_FRAMEMASK = 0x7fff;

    doom::SpriteDef& def = m_mobj->getGame()->m_spriteDefs[m_mobj->spritenum];
    if (def.m_spriteFrames.empty()) return;
    doom::SpriteFrame& frame = def.m_spriteFrames[m_mobj->frame & FF_FRAMEMASK];

    uint32_t idx = 0;

    if (frame.m_rotate) {
        // TODO smoothing
        doom::Fixed fx = m_mobj->x;
        doom::Fixed fy = m_mobj->y;
        // choose a different rotation based on player view
        doom::Angle rot;
        doom::Angle ang =
            m_mobj->getGame()->pointToAngle2(m_mobj->getGame()->m_viewX, m_mobj->getGame()->m_viewY, fx, fy);
        if (frame.m_idx[0] == frame.m_idx[1]) {
            rot = (ang - m_mobj->angle + (doom::Angle)(doom::ANG45 / 2) * 9) >> 28;
        } else {
            rot = (ang - m_mobj->angle + (doom::Angle)(doom::ANG45 / 2) * 9 - (doom::Angle)(doom::ANG180 / 16)) >> 28;
        }
        instance.m_flip = (bool)(frame.m_flip & (1 << rot));
        idx = frame.m_idx[rot];
    } else {
        idx = frame.m_idx[0];
        instance.m_flip = (bool)(frame.m_flip & 1);
    }

    if (idx != instance.m_textureIndex) {
        auto& entry = WadManager::get()->getSprites()[idx];
        instance.m_textureIndex = idx;
        instance.m_leftOffset = entry.m_patch->m_leftOffset;
        instance.m_topOffset = entry.m_patch->m_topOffset;

        float y1 = entry.m_patch->m_topOffset;
        float y2 = y1 - entry.m_patch->m_height;
        if (y2 < 0 && y2 >= -10.f * 128.f &&
            !(m_mobj->flags & (doom::MF_SPAWNCEILING | doom::MF_FLOAT | doom::MF_MISSILE | doom::MF_NOGRAVITY)) &&
            !(m_mobj->flags & doom::MF_CORPSE && m_mobj->tics == -1)) {
            m_cachedYOffset = -y2;
            instance.m_position.y = m_mobj->z.toFloat() + m_cachedYOffset;
        }
    }
}