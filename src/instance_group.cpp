#include "instance_group.hpp"
#include "app.hpp"
#include "engine/render/buffer.hpp"
#include "nvrhi/nvrhi.h"
#include "shaders.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include "doom/game.hpp"
#include <algorithm>

struct FuzzPushConstants {
    float m_ratio;
    float m_seed;
};

InstanceGroup::InstanceGroup(Buffer sectorBuffer, doom::Game* game, nvrhi::BindingSetHandle sceneSet, bool fuzz)
    : m_sceneBindingSet(sceneSet)
    , m_fuzz(fuzz)
    , m_game(game) {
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
        pipelineDesc.renderState.depthStencilState.setDepthFunc(nvrhi::ComparisonFunc::Greater);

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
        pipelineDesc.renderState.depthStencilState.setDepthFunc(nvrhi::ComparisonFunc::Greater);

        nvrhi::FramebufferInfo info;
        info.sampleCount = 1;
        info.sampleQuality = 0;
        info.depthFormat = nvrhi::Format::D32;
        info.addColorFormat(nvrhi::Format::RGBA8_UNORM);
        m_fuzzyPipeline = device->createGraphicsPipeline(pipelineDesc, info);
    }

    m_instanceBuffer = utils::getStructuredBuffer(App::get()->getDeviceManager(), sizeof(InstanceData), INSTANCE_SIZE);

    {
        auto gpuData = &WadManager::get()->getSpriteGPUData(*game);

        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_instanceBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(2, sectorBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(6, gpuData->spriteDefBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(7, gpuData->spriteDataBuffer.getHandle()));
        m_bindingSet = device->createBindingSet(setDesc, m_bindingLayout);
    }

    {
        nvrhi::BindingSetDesc setDesc;
        setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(FuzzPushConstants)));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(5, WadManager::get()->getFuzzyTexture()->getHandle()));
        m_fuzzySet = device->createBindingSet(setDesc, m_fuzzyLayout);
    }
}

static size_t getMobjThreshold() {
    auto& pool = utils::getThreadPool();
    if (pool.get_thread_count() <= 1) {
        return std::numeric_limits<size_t>::max();
    }

    std::random_device rd;
    std::mt19937 g(rd());

    constexpr size_t maxTestSize = 65536;
    std::vector<InstanceData> dummyMobjs(maxTestSize);
    std::vector<InstanceData*> dummyPtrs(maxTestSize);
    std::vector<InstanceData> dummyOut(maxTestSize);
    
    std::shuffle(dummyPtrs.begin(), dummyPtrs.end(), g);

    for (size_t i = 0; i < maxTestSize; ++i) {
        dummyPtrs[i] = &dummyMobjs[i];
    }

    pool.submit_loop(0, maxTestSize, [&](size_t i) { dummyOut[i] = *dummyPtrs[i]; }).wait();

    for (size_t n = 256; n <= maxTestSize; n *= 2) {
        constexpr int runs = 5;

        auto t0 = std::chrono::steady_clock::now();
        for (int r = 0; r < runs; ++r) {
            for (size_t i = 0; i < n; ++i) {
                dummyOut[i] = *dummyPtrs[i];
            }
        }
        auto singleTime = std::chrono::steady_clock::now() - t0;

        auto t1 = std::chrono::steady_clock::now();
        for (int r = 0; r < runs; ++r) {
            pool.submit_loop(0, n, [&](size_t i) { dummyOut[i] = *dummyPtrs[i]; }).wait();
        }
        auto threadedTime = std::chrono::steady_clock::now() - t1;

        if (threadedTime < singleTime) {
            return n;
        }
    }

    return std::numeric_limits<size_t>::max();
}

void InstanceGroup::draw(nvrhi::ICommandList* cmd, nvrhi::GraphicsState& state) {
    if (m_mobjData.empty()) return;

    cmd->clearState();

    if (m_instances.size() != m_mobjData.size()) {
        resize();
    }

    static const size_t s_threadThreshold = getMobjThreshold();

    if (m_mobjData.size() >= s_threadThreshold) {
        auto future = utils::getThreadPool().submit_loop(
            0, m_mobjData.size(), [&](const size_t i) { m_instances[i] = *m_mobjData[i]; });
        future.wait();
    } else {
        for (size_t i = 0; i < m_mobjData.size(); ++i) {
            m_instances[i] = *m_mobjData[i];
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
        constexpr int factor = 1103515245;
        int seed = 0xD00D;

        seed = seed * factor + m_game->m_gameTic;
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
    m_instances.resize(m_mobjData.size());
}