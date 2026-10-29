#include "instance_group.hpp"
#include "BS_thread_pool.hpp"
#include "app.hpp"
#include "doom/player.hpp"
#include "engine/render/buffer.hpp"
#include "nvrhi/nvrhi.h"
#include "shaders.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "doom/game.hpp"

struct FuzzPushConstants {
    float m_ratio;
    float m_seed;
};

InstanceGroup::InstanceGroup(Buffer sectorBuffer, doom::Game* game, nvrhi::BindingSetHandle sceneSet, bool fuzz)
    : m_sceneBindingSet(sceneSet)
    , m_fuzz(fuzz)
    , m_spriteGPUData(&WadManager::get()->getSpriteGPUData(*game)) {
    auto device = App::get()->getDeviceManager()->getDevice();

    m_mesh.addVertex({{0.f, -1.f, 0.0f}, {0.0f, 1.0f}});
    m_mesh.addVertex({{1.f, -1.f, 0.0f}, {1.0f, 1.0f}});
    m_mesh.addVertex({{1.f, 0.f, 0.0f}, {1.0f, 0.0f}});
    m_mesh.addVertex({{0.f, 0.f, 0.0f}, {0.0f, 0.0f}});
    m_mesh.addIndex(2);
    m_mesh.addIndex(1);
    m_mesh.addIndex(0);
    m_mesh.addIndex(3);
    m_mesh.addIndex(2);
    m_mesh.addIndex(0);
    m_mesh.build(true);

    {
        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.setVisibility(nvrhi::ShaderType::All);
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1));
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(2));
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(6));
        layoutDesc.addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(7));
        m_bindingLayout = device->createBindingLayout(layoutDesc);
    }

    {
        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.setVisibility(nvrhi::ShaderType::All);
        layoutDesc.addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(FuzzPushConstants)));
        layoutDesc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(5));
        m_fuzzyLayout = device->createBindingLayout(layoutDesc);
    }

    if (!fuzz) {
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
        pipelineDesc.addBindingLayout(m_bindingLayout);
        pipelineDesc.addBindingLayout(WadManager::get()->getSpriteTable()->getLayout());

        nvrhi::FramebufferInfo info;
        info.sampleCount = 1;
        info.sampleQuality = 0;
        info.depthFormat = nvrhi::Format::D32;
        info.addColorFormat(nvrhi::Format::RGBA8_UNORM);
        m_pipeline = device->createGraphicsPipeline(pipelineDesc, info);
    } else {
        auto vs = Shaders::getFuzzVertexShader();
        auto ps = Shaders::getFuzzPixelShader();

        nvrhi::InputLayoutHandle inputLayout =
            device->createInputLayout(Vertex::attributes.data(), uint32_t(Vertex::attributes.size()), vs->getHandle());

        nvrhi::GraphicsPipelineDesc pipelineDesc;
        pipelineDesc.setPrimType(nvrhi::PrimitiveType::TriangleList);
        pipelineDesc.renderState.depthStencilState.enableDepthTest();
        pipelineDesc.renderState.depthStencilState.enableDepthWrite();
        pipelineDesc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
        pipelineDesc.renderState.blendState.setRenderTarget(0,
                                                            nvrhi::BlendState::RenderTarget()
                                                                .enableBlend()
                                                                .setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
                                                                .setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
                                                                .setSrcBlendAlpha(nvrhi::BlendFactor::One)
                                                                .setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha)
                                                                .setBlendOp(nvrhi::BlendOp::Add)
                                                                .setBlendOpAlpha(nvrhi::BlendOp::Add));
        pipelineDesc.setInputLayout(inputLayout).setVertexShader(vs->getHandle()).setPixelShader(ps->getHandle());
        pipelineDesc.addBindingLayout(m_sceneBindingSet->getLayout());
        pipelineDesc.addBindingLayout(m_bindingLayout);
        pipelineDesc.addBindingLayout(m_fuzzyLayout);
        pipelineDesc.addBindingLayout(WadManager::get()->getSpriteTable()->getLayout());

        nvrhi::FramebufferInfo info;
        info.sampleCount = 1;
        info.sampleQuality = 0;
        info.depthFormat = nvrhi::Format::D32;
        info.addColorFormat(nvrhi::Format::RGBA8_UNORM);
        m_fuzzyPipeline = device->createGraphicsPipeline(pipelineDesc, info);
    }

    m_instanceBuffer = utils::getStructuredBuffer(App::get()->getDeviceManager(), sizeof(InstanceData), INSTANCE_SIZE);

    {
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_instanceBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(2, sectorBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(6, m_spriteGPUData->spriteDefBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(7, m_spriteGPUData->spriteDataBuffer.getHandle()));
        m_bindingSet = device->createBindingSet(setDesc, m_bindingLayout);
    }

    {
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(FuzzPushConstants)));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(5, WadManager::get()->getFuzzyTexture()->getHandle()));
        m_fuzzySet = device->createBindingSet(setDesc, m_fuzzyLayout);
    }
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
                updateInstance(entry.m_mobj, data);
            });
        loopFuture.wait();
    } else {
        for (size_t i = 0; i < m_mobjs.size(); i++) {
            MobjData& entry = m_mobjs[i];
            InstanceData& data = m_instances[i];
            updateInstance(entry.m_mobj, data);
        }
    }

    m_instanceBuffer.write(cmd, m_instances.data(), sizeof(InstanceData) * m_instances.size());

    if (m_fuzz) {
        state.pipeline = m_fuzzyPipeline;
        state.bindings = {m_sceneBindingSet, m_bindingSet, m_fuzzySet, WadManager::get()->getSpriteTable()};
    } else {
        state.pipeline = m_pipeline;
        state.bindings = {m_sceneBindingSet, m_bindingSet, WadManager::get()->getSpriteTable()};
    }
    state.vertexBuffers = {{m_mesh.getVertexBuffer(), 0, 0}};
    state.indexBuffer = {m_mesh.getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
    cmd->setGraphicsState(state);

    if (m_fuzz) {
        // Large integers converted to float can lose precision, causing
        // problems in the shader.  Since the tic and sprite count are just
        // used for randomness, munge them down and convert to float with
        // double precision here
        constexpr int factor = 1103515245;
        int seed = 0xD00D;

        seed = seed * factor + game->m_gameTic;
        seed = seed * factor + (-1);
        seed *= factor;
        FuzzPushConstants pc = {0, float(seed) / INT_MAX};
        cmd->setPushConstants(&pc, sizeof(FuzzPushConstants));
    }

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
        updateInstance(entry.m_mobj, data);
    }
}

void InstanceGroup::updateInstance(doom::Mobj* mobj, InstanceData& instance) {
    instance.m_position = {mobj->x.toFloat(), mobj->z.toFloat(), mobj->y.toFloat()};
    instance.m_angleInt = mobj->angle;
    instance.m_sectorIndex = mobj->m_sectorIndex;
    instance.m_frameIndex = m_spriteGPUData->spriteRanges[mobj->spritenum] + (mobj->frame & doom::FF_FRAMEMASK);
    instance.setFlag(InstanceData::Fullbright, mobj->frame & doom::FF_FULLBRIGHT);
    instance.setFlag(
        InstanceData::ApplyVerticalOffset,
        (!(mobj->flags & (doom::MF_SPAWNCEILING | doom::MF_FLOAT | doom::MF_MISSILE | doom::MF_NOGRAVITY)) &&
         !(mobj->flags & doom::MF_CORPSE && mobj->tics == -1)));
}