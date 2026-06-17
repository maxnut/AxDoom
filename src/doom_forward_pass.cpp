#include "doom_forward_pass.hpp"
#include "doom/player.hpp"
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

struct PspritePushConstants {
    glm::vec2 pos;
    uint32_t texture;
    uint32_t sector;
};

DoomForwardPass::DoomForwardPass(DeviceManager* deviceManager,
                                 Buffer sceneConstants,
                                 Buffer sectorBuffer,
                                 Buffer sidedefBuffer,
                                 doom::Player* player)
    : RenderPass(deviceManager)
    , m_sceneConstants(sceneConstants)
    , m_sectorBuffer(sectorBuffer)
    , m_sidedefBuffer(sidedefBuffer)
    , m_player(player) {
    createBindingSets();
    createPipelines();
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
            state.pipeline = m_pipeline;
        } else {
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

    drawPsprites(ctx);
}

void DoomForwardPass::drawPsprites(const RenderContext& ctx) {
    if (!m_player)
        return;

    auto device = App::get()->getDeviceManager()->getDevice();
    auto& sprites = WadManager::get()->getSprites();

    static std::shared_ptr<Mesh> s_mesh;
    if (!s_mesh) {
        s_mesh = std::make_shared<Mesh>();
        s_mesh->addVertex({{-0.5f, -0.5f, 0.0f}, {0.0f, 1.0f}});
        s_mesh->addVertex({{0.5f, -0.5f, 0.0f}, {1.0f, 1.0f}});
        s_mesh->addVertex({{0.5f, 0.5f, 0.0f}, {1.0f, 0.0f}});
        s_mesh->addVertex({{-0.5f, 0.5f, 0.0f}, {0.0f, 0.0f}});
        s_mesh->addIndex(2);
        s_mesh->addIndex(1);
        s_mesh->addIndex(0);
        s_mesh->addIndex(3);
        s_mesh->addIndex(2);
        s_mesh->addIndex(0);
        s_mesh->build(true);
    }

    nvrhi::ICommandList* cmd = ctx.m_cmdList;
    cmd->clearState();

    nvrhi::GraphicsState state;
    state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
    state.framebuffer = m_framebuffer;

    state.pipeline = m_pspritePipeline;
    state.vertexBuffers = {{s_mesh->getVertexBuffer(), 0, 0}};
    state.indexBuffer = {s_mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
    state.bindings = {m_pspriteBindingSet, WadManager::get()->getSpriteTable()};
    cmd->setGraphicsState(state);

    nvrhi::DrawArguments args;
    args.setVertexCount(6);

    for(auto& psp : m_player->psprites) {
        if(!psp.state) continue;
        doom::Spritenum num = psp.state->m_sprite;

        doom::SpriteDef& def = m_player->getGame()->m_spriteDefs[num];
        doom::SpriteFrame& frame = def.m_spriteFrames[psp.state->m_frame & doom::FF_FRAMEMASK];

        uint32_t idx = frame.m_idx[0];
        auto& entry = sprites[idx];

        PspritePushConstants pc{{0, 0}, idx, m_player->subsector->sector->m_sectorIndex};
        cmd->setPushConstants(&pc, sizeof(PspritePushConstants));
        cmd->drawIndexed(args);
    }
}

void DoomForwardPass::createInstanceGroups(const std::vector<doom::Mobj*>& mobjs, doom::Game* game) {
    auto device = App::get()->getDeviceManager()->getDevice();

    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.setVisibility(nvrhi::ShaderType::All);
    layoutDesc.addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0));
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(3));
    layoutDesc.addItem(nvrhi::BindingLayoutItem::Texture_SRV(4));

    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getPalettesTexture()->getHandle()));
    setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(4, WadManager::get()->getColormapTexture()->getHandle()));

    auto set = device->createBindingSet(setDesc, device->createBindingLayout(layoutDesc));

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

void DoomForwardPass::createBindingSets() {
    auto deviceManager = App::get()->getDeviceManager();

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

    {
        nvrhi::BindingLayoutDesc layoutDesc;
        nvrhi::BindingSetDesc setDesc;

        layoutDesc.setVisibility(nvrhi::ShaderType::All)
            .addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
            .addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(DoomPushConstants)))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(3));

        setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(DoomPushConstants)));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_sectorBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(2, WadManager::get()->getPalettesTexture()->getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getColormapTexture()->getHandle()));

        m_pspriteBindingSet = deviceManager->getDevice()->createBindingSet(
            setDesc, deviceManager->getDevice()->createBindingLayout(layoutDesc));
    }
}

void DoomForwardPass::createPipelines() {
    auto device = App::get()->getDeviceManager()->getDevice();

    nvrhi::FramebufferInfo fbInfo;
    fbInfo.sampleCount = 1;
    fbInfo.sampleQuality = 0;
    fbInfo.depthFormat = nvrhi::Format::D32;
    fbInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);

    nvrhi::GraphicsPipelineDesc base;
    base.setPrimType(nvrhi::PrimitiveType::TriangleList);
    base.renderState.depthStencilState.enableDepthTest();
    base.renderState.depthStencilState.enableDepthWrite();
    base.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;

    {
        nvrhi::InputLayoutHandle inputLayout = device->createInputLayout(DoomVertex::attributes.data(),
                                                                         uint32_t(DoomVertex::attributes.size()),
                                                                         Shaders::getBaseVertexShader()->getHandle());

        nvrhi::GraphicsPipelineDesc pDesc = base;
        pDesc.bindingLayouts.push_back(m_sceneBindingSet->getLayout());
        pDesc.bindingLayouts.push_back(WadManager::get()->getTextureTable()->getLayout());
        pDesc.setInputLayout(inputLayout)
            .setVertexShader(Shaders::getBaseVertexShader()->getHandle())
            .setPixelShader(Shaders::getBasePixelShader()->getHandle());

        m_pipeline = device->createGraphicsPipeline(pDesc, fbInfo);
    }

    {
        nvrhi::InputLayoutHandle inputLayout = device->createInputLayout(DoomVertex::attributes.data(),
                                                                         uint32_t(DoomVertex::attributes.size()),
                                                                         Shaders::getSkyVertexShader()->getHandle());

        nvrhi::GraphicsPipelineDesc pDesc = base;
        pDesc.bindingLayouts.push_back(m_sceneBindingSet->getLayout());
        pDesc.bindingLayouts.push_back(WadManager::get()->getTextureTable()->getLayout());
        pDesc.setInputLayout(inputLayout)
            .setVertexShader(Shaders::getSkyVertexShader()->getHandle())
            .setPixelShader(Shaders::getSkyPixelShader()->getHandle());

        m_skyPipeline = device->createGraphicsPipeline(pDesc, fbInfo);
    }

    {
        nvrhi::InputLayoutHandle inputLayout =
            device->createInputLayout(Vertex::attributes.data(),
                                      uint32_t(Vertex::attributes.size()),
                                      Shaders::getPspriteVertexShader()->getHandle());

        nvrhi::GraphicsPipelineDesc pDesc = base;
        pDesc.bindingLayouts.push_back(m_pspriteBindingSet->getLayout());
        pDesc.bindingLayouts.push_back(WadManager::get()->getSpriteTable()->getLayout());
        pDesc.setInputLayout(inputLayout)
            .setVertexShader(Shaders::getPspriteVertexShader()->getHandle())
            .setPixelShader(Shaders::getPspritePixelShader()->getHandle());

        m_pspritePipeline = device->createGraphicsPipeline(pDesc, fbInfo);
    }
}