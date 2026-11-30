#include "doom_transparency_pass.hpp"
#include "doom_vertex.hpp"
#include "app.hpp"
#include "engine/core/device_manager.hpp"
#include "shaders.hpp"
#include "wad_manager.hpp"

using namespace doom;

DoomTransparencyPass::DoomTransparencyPass(Buffer sceneConstants, Buffer sectorBuffer, Buffer sidedefBuffer)
    : m_sceneConstants(sceneConstants)
    , m_sectorBuffer(sectorBuffer)
    , m_sidedefBuffer(sidedefBuffer) {
    createBindingSets();
    createPipelines();
}

void DoomTransparencyPass::resize(glm::vec2 res, nvrhi::TextureHandle depth) {
    auto device = App::get()->getDeviceManager()->getDevice();

    nvrhi::TextureDesc texDesc;
    texDesc.setDimension(nvrhi::TextureDimension::Texture2D)
        .setWidth(res.x)
        .setHeight(res.y)
        .setSampleCount(1)
        .setIsRenderTarget(true)
        .enableAutomaticStateTracking(nvrhi::ResourceStates::RenderTarget)
        .setKeepInitialState(true);

    texDesc.setFormat(nvrhi::Format::RGBA8_UNORM);
    texDesc.setUseClearValue(true);
    texDesc.setClearValue(nvrhi::Color(0.0f, 0.0f, 0.0f, 0.0f));
    m_accum = device->createTexture(texDesc);

    texDesc.setFormat(nvrhi::Format::R8_UNORM);
    texDesc.setUseClearValue(true);
    texDesc.setClearValue(nvrhi::Color(1.0f, 1.0f, 1.0f, 1.0f));
    m_reveal = device->createTexture(texDesc);

    nvrhi::FramebufferDesc fbDesc;
    fbDesc.addColorAttachment(m_accum);
    fbDesc.addColorAttachment(m_reveal);
    fbDesc.setDepthAttachment(depth);
    m_framebuffer = device->createFramebuffer(fbDesc);
    m_emptyClear = false;
}

void DoomTransparencyPass::draw(const DoomRenderContext& ctx, std::span<std::shared_ptr<DoomMesh>> meshes) {
    nvrhi::ICommandList* cmd = ctx.m_cmd;
    if (meshes.empty()) {
        if (!m_emptyClear) {
            // manual clear once, since we don't begin the render pass, clearValue will not work
            nvrhi::utils::ClearColorAttachment(cmd, m_framebuffer, 0, nvrhi::Color(0, 0, 0, 0));
            nvrhi::utils::ClearColorAttachment(cmd, m_framebuffer, 1, nvrhi::Color(1, 1, 1, 1));
            m_emptyClear = true;
        }
        return;
    }

    auto fbi = m_framebuffer->getFramebufferInfo();
    Renderer* r = App::get()->getRenderer();

    nvrhi::GraphicsState state;
    state.framebuffer = m_framebuffer;
    auto viewport = fbi.getViewport();
    viewport.maxY -= (fbi.height - r->getViewHeight()) / 2.f;
    state.viewport.addViewport(viewport);
    state.viewport.addScissorRect({0, (int)fbi.width, 0, r->getViewHeight()});
    state.bindings = {m_sceneBindingSet, WadManager::get()->getTextureTable()};

    for (auto& mesh : meshes) {
        state.pipeline = m_pipeline;

        state.vertexBuffers = {{mesh->getVertexBuffer(), 0, 0}};
        state.indexBuffer = {mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
        cmd->setGraphicsState(state);

        nvrhi::DrawArguments args;
        args.setVertexCount(mesh->getIndexBuffer()->getDesc().byteSize / sizeof(uint32_t));
        cmd->drawIndexed(args);
    }
}

void DoomTransparencyPass::createBindingSets() {
    auto deviceManager = App::get()->getDeviceManager();

    {
        nvrhi::BindingLayoutDesc layoutDesc;
        nvrhi::BindingSetDesc setDesc;

        layoutDesc.setVisibility(nvrhi::ShaderType::All)
            .addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(3))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(4));

        setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(0, m_sectorBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_sidedefBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(2, WadManager::get()->getPalettesTexture()->getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getColormapTexture()->getHandle()));
        setDesc.addItem(
            nvrhi::BindingSetItem::StructuredBuffer_SRV(4, WadManager::get()->getTextureInfo().getHandle()));

        m_sceneBindingSet = deviceManager->getDevice()->createBindingSet(
            setDesc, deviceManager->getDevice()->createBindingLayout(layoutDesc));
    }
}

void DoomTransparencyPass::createPipelines() {
    auto device = App::get()->getDeviceManager()->getDevice();

    nvrhi::FramebufferInfo fbInfo;
    fbInfo.sampleCount = 1;
    fbInfo.sampleQuality = 0;
    fbInfo.depthFormat = nvrhi::Format::D32;
    fbInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
    fbInfo.addColorFormat(nvrhi::Format::R8_UNORM);

    nvrhi::GraphicsPipelineDesc base;
    base.setPrimType(nvrhi::PrimitiveType::TriangleList);
    base.renderState.depthStencilState.enableDepthTest();
    base.renderState.depthStencilState.disableDepthWrite();
    base.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
    base.renderState.depthStencilState.setDepthFunc(nvrhi::ComparisonFunc::Greater);

    base.renderState.blendState.setRenderTarget(0,
                                                nvrhi::BlendState::RenderTarget()
                                                    .enableBlend()
                                                    .setBlendOp(nvrhi::BlendOp::Add)
                                                    .setBlendOpAlpha(nvrhi::BlendOp::Add)
                                                    .setDestBlendAlpha(nvrhi::BlendFactor::One)
                                                    .setSrcBlendAlpha(nvrhi::BlendFactor::One)
                                                    .setDestBlend(nvrhi::BlendFactor::One)
                                                    .setSrcBlend(nvrhi::BlendFactor::One));

    base.renderState.blendState.setRenderTarget(1,
                                                nvrhi::BlendState::RenderTarget()
                                                    .enableBlend()
                                                    .setBlendOp(nvrhi::BlendOp::Add)
                                                    .setDestBlend(nvrhi::BlendFactor::OneMinusSrcAlpha)
                                                    .setSrcBlend(nvrhi::BlendFactor::Zero));

    {
        nvrhi::InputLayoutHandle inputLayout = device->createInputLayout(DoomVertex::attributes.data(),
                                                                         uint32_t(DoomVertex::attributes.size()),
                                                                         Shaders::getBaseVertexShader()->getHandle());

        nvrhi::GraphicsPipelineDesc pDesc = base;
        pDesc.bindingLayouts.push_back(m_sceneBindingSet->getLayout());
        pDesc.bindingLayouts.push_back(WadManager::get()->getTextureTable()->getLayout());
        pDesc.setInputLayout(inputLayout)
            .setVertexShader(Shaders::getTranVertexShader()->getHandle())
            .setPixelShader(Shaders::getTranPixelShader()->getHandle());

        m_pipeline = device->createGraphicsPipeline(pDesc, fbInfo);
    }
}