#include "doom_forward_pass.hpp"
#include "doom_vertex.hpp"
#include "engine/core/app.hpp"
#include "engine/core/device_manager.hpp"
#include "engine/render/mesh.hpp"
#include "engine/world/render_scene.hpp"
#include "glm/ext/matrix_float4x4.hpp"
#include "instance_group.hpp"
#include "nvrhi/nvrhi.h"
#include "nvrhi/utils.h"
#include "shaders.hpp"
#include <algorithm>

struct DoomPushConstants {
    glm::mat4x4 model;
    uint32_t kind;
};

DoomForwardPass::DoomForwardPass(DeviceManager* deviceManager, Buffer sceneConstants, Buffer sectorBuffer, Buffer sidedefBuffer)
    : RenderPass(deviceManager)
    , m_sceneConstants(sceneConstants)
    , m_sectorBuffer(sectorBuffer)
    , m_sidedefBuffer(sidedefBuffer)
     {
    nvrhi::BindingLayoutDesc layoutDesc;
    nvrhi::BindingSetDesc setDesc;

    layoutDesc.setVisibility(nvrhi::ShaderType::All)
        .addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(DoomPushConstants)))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(2))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(3))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(4));

    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(DoomPushConstants)));
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_sectorBuffer.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(2, m_sidedefBuffer.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getPalettesTexture()->getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(4, WadManager::get()->getColormapTexture()->getHandle()));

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
        if (entry.m_skip || !entry.m_mesh)
            continue;
        if (!entry.m_bounds.testFrustum(scene.m_camera.m_frustumPlanes))
            continue;

        DoomMesh* doomMesh = (DoomMesh*)entry.m_mesh;

        if (doomMesh->getKind() <= DoomMesh::Kind::Ceiling) {
            if (!m_pipeline) {
                nvrhi::InputLayoutHandle inputLayout = App::get()->getDeviceManager()->getDevice()->createInputLayout(
                    DoomVertex::attributes.data(),
                    uint32_t(DoomVertex::attributes.size()),
                    Shaders::getBaseVertexShader()->getHandle());

                nvrhi::GraphicsPipelineDesc pDesc;
                pDesc.setPrimType(nvrhi::PrimitiveType::TriangleList);
                pDesc.renderState.depthStencilState.enableDepthTest();
                pDesc.renderState.depthStencilState.enableDepthWrite();
                pDesc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
                pDesc.bindingLayouts.push_back(m_sceneBindingSet->getLayout());
                pDesc.bindingLayouts.push_back(WadManager::get()->getTextureTable()->getLayout());
                pDesc.setInputLayout(inputLayout)
                    .setVertexShader(Shaders::getBaseVertexShader()->getHandle())
                    .setPixelShader(Shaders::getBasePixelShader()->getHandle());

                nvrhi::FramebufferInfo fbInfo;
                fbInfo.sampleCount = 1;
                fbInfo.sampleQuality = 0;
                fbInfo.depthFormat = nvrhi::Format::D32;
                fbInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
                m_pipeline = App::get()->getDeviceManager()->getDevice()->createGraphicsPipeline(pDesc, fbInfo);
            }
            state.pipeline = m_pipeline;
        } else {
            if (!m_skyPipeline) {
                nvrhi::InputLayoutHandle inputLayout = App::get()->getDeviceManager()->getDevice()->createInputLayout(
                    DoomVertex::attributes.data(),
                    uint32_t(DoomVertex::attributes.size()),
                    Shaders::getSkyVertexShader()->getHandle());

                nvrhi::GraphicsPipelineDesc pDesc;
                pDesc.setPrimType(nvrhi::PrimitiveType::TriangleList);
                pDesc.renderState.depthStencilState.enableDepthTest();
                pDesc.renderState.depthStencilState.enableDepthWrite();
                pDesc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
                pDesc.bindingLayouts.push_back(m_sceneBindingSet->getLayout());
                pDesc.bindingLayouts.push_back(WadManager::get()->getTextureTable()->getLayout());
                pDesc.setInputLayout(inputLayout)
                    .setVertexShader(Shaders::getSkyVertexShader()->getHandle())
                    .setPixelShader(Shaders::getSkyPixelShader()->getHandle());

                nvrhi::FramebufferInfo fbInfo;
                fbInfo.sampleCount = 1;
                fbInfo.sampleQuality = 0;
                fbInfo.depthFormat = nvrhi::Format::D32;
                fbInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
                m_skyPipeline = App::get()->getDeviceManager()->getDevice()->createGraphicsPipeline(pDesc, fbInfo);
            }
            state.pipeline = m_skyPipeline;
        }

        state.vertexBuffers = {{entry.m_mesh->getVertexBuffer(), 0, 0}};
        state.indexBuffer = {entry.m_mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
        state.bindings = {m_sceneBindingSet, WadManager::get()->getTextureTable()};
        cmd->setGraphicsState(state);

        DoomPushConstants pc = {entry.m_model, (uint32_t)doomMesh->getKind()};

        cmd->setPushConstants(&pc, sizeof(DoomPushConstants));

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

void DoomForwardPass::createInstanceGroups(const std::vector<doom::Mobj*>& mobjs,
                                           doom::Game* game) {
    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.setVisibility(nvrhi::ShaderType::All);
    layoutDesc.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0));
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(3));
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(4));

    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getPalettesTexture()->getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(4, WadManager::get()->getColormapTexture()->getHandle()));

    auto set = App::get()->getDeviceManager()->getDevice()->createBindingSet(
        setDesc, App::get()->getDeviceManager()->getDevice()->createBindingLayout(layoutDesc));

    m_groups.clear();
    for (size_t i = 0; i < mobjs.size(); i += InstanceGroup::INSTANCE_SIZE) {
        InstanceGroup group(m_sectorBuffer, game, set);
        for (size_t j = i; j < std::min(size_t(i + InstanceGroup::INSTANCE_SIZE), mobjs.size()); j++) {
            group.m_mobjs.push_back({mobjs[j]});
        }
        m_groups.push_back(group);
    }
    m_groups.push_back(InstanceGroup(m_sectorBuffer, game, set));
}