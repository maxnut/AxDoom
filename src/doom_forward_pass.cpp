#include "doom_forward_pass.hpp"
#include "engine/core/app.hpp"
#include "engine/core/device_manager.hpp"
#include "engine/render/mesh.hpp"
#include "engine/world/render_scene.hpp"
#include "glm/ext/matrix_float4x4.hpp"
#include "glm/gtc/type_ptr.hpp"
#include "instance_group.hpp"
#include "nvrhi/nvrhi.h"
#include "nvrhi/utils.h"
#include <algorithm>

DoomForwardPass::DoomForwardPass(DeviceManager* deviceManager, Buffer sceneConstants)
    : RenderPass(deviceManager)
    , m_sceneConstants(sceneConstants) {
    nvrhi::BindingLayoutDesc layoutDesc;
    nvrhi::BindingSetDesc setDesc;

    layoutDesc.setVisibility(nvrhi::ShaderType::All)
        .addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(glm::mat4x4)));
    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(glm::mat4x4)));

    m_sceneBindingSet = deviceManager->getDevice()->createBindingSet(
        setDesc, deviceManager->getDevice()->createBindingLayout(layoutDesc));

    m_pipelineCache.m_baseDesc = nvrhi::GraphicsPipelineDesc();
    m_pipelineCache.m_baseDesc.setPrimType(nvrhi::PrimitiveType::TriangleList);
    m_pipelineCache.m_baseDesc.renderState.depthStencilState.enableDepthTest();
    m_pipelineCache.m_baseDesc.renderState.depthStencilState.enableDepthWrite();
    m_pipelineCache.m_baseDesc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
    m_pipelineCache.m_baseDesc.bindingLayouts.resize(1);
    m_pipelineCache.m_baseDesc.bindingLayouts[0] = m_sceneBindingSet->getLayout();

    m_pipelineCache.m_baseFbInfo.sampleCount = 1;
    m_pipelineCache.m_baseFbInfo.sampleQuality = 0;
    m_pipelineCache.m_baseFbInfo.depthFormat = nvrhi::Format::D32;
    m_pipelineCache.m_baseFbInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
}

void DoomForwardPass::compile(glm::vec2 res) {
    auto device = m_deviceManager->getDevice();

    nvrhi::TextureDesc texDesc;
    texDesc.setDimension(nvrhi::TextureDimension::Texture2D)
        .setWidth(res.x)
        .setHeight(res.y)
        .setSampleCount(1)
        .setIsRenderTarget(true)
        .enableAutomaticStateTracking(nvrhi::ResourceStates::RenderTarget)
        .setKeepInitialState(true);

    texDesc.setFormat(nvrhi::Format::RGBA8_UNORM).setDebugName("Custom_Output");
    m_out = device->createTexture(texDesc);

    texDesc.setFormat(nvrhi::Format::D32).setDebugName("Forward_Depth");
    texDesc.enableAutomaticStateTracking(nvrhi::ResourceStates::DepthWrite);
    m_depth = device->createTexture(texDesc);

    nvrhi::FramebufferDesc fbDesc;
    fbDesc.addColorAttachment(m_out);
    fbDesc.setDepthAttachment(m_depth);
    m_framebuffer = device->createFramebuffer(fbDesc);

    addWrite("Custom_Output", m_out);
}

void DoomForwardPass::draw(const RenderContext& ctx) {
    auto cmd = ctx.m_cmdList;
    auto& scene = ctx.m_scene;
    nvrhi::utils::ClearColorAttachment(cmd, m_framebuffer, 0, nvrhi::Color(0, 0, 0, 1));
    nvrhi::utils::ClearDepthStencilAttachment(cmd, m_framebuffer, 1.0f, 0);

    Material* m_currentMaterial = nullptr;
    nvrhi::GraphicsState state;
    state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
    state.framebuffer = m_framebuffer;

    for (uint64_t index : scene.m_sortedIndices) {
        const RenderSceneEntry& entry = scene.m_entries[index];
        if (entry.m_skip || !entry.m_mesh || !entry.m_material)
            continue;
        if (!entry.m_bounds.testFrustum(scene.m_camera.m_frustumPlanes))
            continue;

        if (m_currentMaterial != entry.m_material || !state.pipeline) {
            state.pipeline = m_pipelineCache.get(entry.m_material);
            m_currentMaterial = entry.m_material;
        }

        state.vertexBuffers = {{entry.m_mesh->getVertexBuffer(), 0, 0}};
        state.indexBuffer = {entry.m_mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
        auto set = getMaterialSet(m_currentMaterial);
        auto table = getMaterialTable(m_currentMaterial);
        if (set && !table) {
            state.bindings = {set, m_sceneBindingSet};
        } else if (table && !set) {
            state.bindings = {table, m_sceneBindingSet};
        } else if (set && table) {
            state.bindings = {set, m_sceneBindingSet, table};
        } else {
            state.bindings = {m_sceneBindingSet};
        }
        cmd->setGraphicsState(state);
        cmd->setPushConstants(glm::value_ptr(entry.m_model), sizeof(entry.m_model));

        nvrhi::DrawArguments args;
        args.setVertexCount(entry.m_mesh->getIndexBuffer()->getDesc().byteSize / sizeof(uint32_t));
        cmd->drawIndexed(args);
    }

    state = nvrhi::GraphicsState();
    state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
    state.framebuffer = m_framebuffer;

    for (auto& group : m_groups) {
        group.draw(cmd, state);
    }
}

void DoomForwardPass::createInstanceGroups(const std::vector<MobjComponent*>& mobjs, doom::Game* game) {
    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.setVisibility(nvrhi::ShaderType::All);
    layoutDesc.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0));
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Sampler(0));

    auto sampler = App::get()->getDeviceManager()->getDevice()->createSampler(
        nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::Wrap).setAllFilters(false));

    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Sampler(0, sampler));
    auto set = App::get()->getDeviceManager()->getDevice()->createBindingSet(
        setDesc, App::get()->getDeviceManager()->getDevice()->createBindingLayout(layoutDesc));

    m_groups.clear();
    for (size_t i = 0; i < mobjs.size(); i += InstanceGroup::INSTANCE_SIZE) {
        InstanceGroup group(m_sceneConstants, game, set);
        for (size_t j = i; j < std::min(size_t(i + InstanceGroup::INSTANCE_SIZE), mobjs.size()); j++) {
            group.m_mobjs.push_back({mobjs[j], 0});
        }
        m_groups.push_back(group);
    }
}