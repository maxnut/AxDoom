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
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(3))
        .addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(glm::mat4x4)));

    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(2, WadManager::get()->getPalettesTexture()->getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getColormapTexture()->getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(glm::mat4x4)));

    m_sceneBindingSet = deviceManager->getDevice()->createBindingSet(
        setDesc, deviceManager->getDevice()->createBindingLayout(layoutDesc));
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

    nvrhi::GraphicsState state;
    state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
    state.framebuffer = m_framebuffer;

    for (uint64_t index : scene.m_sortedIndices) {
        const RenderSceneEntry& entry = scene.m_entries[index];
        if (entry.m_skip || !entry.m_mesh || !entry.m_material)
            continue;
        if (!entry.m_bounds.testFrustum(scene.m_camera.m_frustumPlanes))
            continue;

        auto set = getMaterialSet(entry.m_material);

        if (!state.pipeline) {
            if (!m_pipeline) {
                nvrhi::InputLayoutHandle inputLayout = App::get()->getDeviceManager()->getDevice()->createInputLayout(
                    DoomVertex::attributes.data(),
                    uint32_t(DoomVertex::attributes.size()),
                    entry.m_material->getVertexShader()->getHandle());

                nvrhi::GraphicsPipelineDesc pDesc;
                pDesc.setPrimType(nvrhi::PrimitiveType::TriangleList);
                pDesc.renderState.depthStencilState.enableDepthTest();
                pDesc.renderState.depthStencilState.enableDepthWrite();
                pDesc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
                pDesc.bindingLayouts.push_back(set->getLayout());
                pDesc.bindingLayouts.push_back(m_sceneBindingSet->getLayout());
                pDesc.setInputLayout(inputLayout)
                    .setVertexShader(entry.m_material->getVertexShader()->getHandle())
                    .setPixelShader(entry.m_material->getPixelShader()->getHandle());

                nvrhi::FramebufferInfo fbInfo;
                fbInfo.sampleCount = 1;
                fbInfo.sampleQuality = 0;
                fbInfo.depthFormat = nvrhi::Format::D32;
                fbInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
                m_pipeline =
                    App::get()->getDeviceManager()->getDevice()->createGraphicsPipeline(pDesc, fbInfo);
            }
            state.pipeline = m_pipeline;
        }

        state.vertexBuffers = {{entry.m_mesh->getVertexBuffer(), 0, 0}};
        state.indexBuffer = {entry.m_mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
        state.bindings = {set, m_sceneBindingSet};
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

void DoomForwardPass::createInstanceGroups(const std::vector<MobjComponent*>& mobjs, doom::Game* game, Buffer sectorBuffer) {
    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.setVisibility(nvrhi::ShaderType::All);
    layoutDesc.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0));
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Sampler(0));
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(3));
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(4));

    auto sampler = App::get()->getDeviceManager()->getDevice()->createSampler(
        nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::Wrap).setAllFilters(false));

    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Sampler(0, sampler));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getPalettesTexture()->getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(4, WadManager::get()->getColormapTexture()->getHandle()));

    auto set = App::get()->getDeviceManager()->getDevice()->createBindingSet(
        setDesc, App::get()->getDeviceManager()->getDevice()->createBindingLayout(layoutDesc));

    m_groups.clear();
    for (size_t i = 0; i < mobjs.size(); i += InstanceGroup::INSTANCE_SIZE) {
        InstanceGroup group(sectorBuffer, game, set);
        for (size_t j = i; j < std::min(size_t(i + InstanceGroup::INSTANCE_SIZE), mobjs.size()); j++) {
            group.m_mobjs.push_back({mobjs[j], 0});
        }
        m_groups.push_back(group);
    }
}