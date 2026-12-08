#include "doom_forward_pass.hpp"
#include "doom/fixed.hpp"
#include "doom/player.hpp"
#include "doom_vertex.hpp"
#include "app.hpp"
#include "engine/core/device_manager.hpp"
#include "engine/render/mesh.hpp"
#include "events.hpp"
#include "instance_group.hpp"
#include "shaders.hpp"
#include "doom/game.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include <ranges>

using namespace doom;

struct DoomPushConstants {
    uint32_t kind;
    uint32_t colormapOverride;
};

struct PspritePushConstants {
    glm::vec4 position;
    uint32_t texture;
    uint32_t sector;
    float m_ratio;
    float m_seed;
};

DoomForwardPass::DoomForwardPass(
    const std::vector<Mobj*>& mobjs, Game* game, Buffer sceneConstants, Buffer sectorBuffer, Buffer sidedefBuffer)
    : m_sceneConstants(sceneConstants)
    , m_sectorBuffer(sectorBuffer)
    , m_sidedefBuffer(sidedefBuffer)
    , m_game(game) {
    createBindingSets();
    createPipelines();
    createInstanceGroups(mobjs, game);

    m_addMobjSubscription = events::mobjAdded.subscribe([&](Mobj* mobj) {
        if (mobj->isInvisible()) return;
        auto& group = mobj->flags & MF_SHADOW ? getFuzzGroup() : getDynamicGroup();
        assert(group.m_mobjs.size() == group.m_instances.size());
        group.m_mobjData.push_back(&mobj->m_gpuData);
        group.m_instances.emplace_back();
        group.resize();
    });

    m_removeMobjSubscription = events::mobjRemoved.subscribe([&](Mobj* mobj) {
        if (mobj->isInvisible()) return;
        for (auto rit = m_groups.rbegin(); rit != m_groups.rend(); rit++) {
            auto& group = *rit;

            auto it = std::find_if(
                group.m_mobjData.begin(), group.m_mobjData.end(), [mobj](InstanceData* data) { return data == &mobj->m_gpuData; });
            if (it != group.m_mobjData.end()) {
                assert(group.m_mobjs.size() == group.m_instances.size());
                int64_t index = std::distance(group.m_mobjData.begin(), it);
                group.m_mobjData.erase(group.m_mobjData.begin() + index);
                group.m_instances.erase(group.m_instances.begin() + index);
                group.resize();
                break;
            }
        }
    });

    m_mesh.addVertex({{-0.5f, -0.5f, 0.0f}, {0.0f, 1.0f}});
    m_mesh.addVertex({{0.5f, -0.5f, 0.0f}, {1.0f, 1.0f}});
    m_mesh.addVertex({{0.5f, 0.5f, 0.0f}, {1.0f, 0.0f}});
    m_mesh.addVertex({{-0.5f, 0.5f, 0.0f}, {0.0f, 0.0f}});
    m_mesh.addIndex(2);
    m_mesh.addIndex(1);
    m_mesh.addIndex(0);
    m_mesh.addIndex(3);
    m_mesh.addIndex(2);
    m_mesh.addIndex(0);
    m_mesh.build(true);
}

DoomForwardPass::~DoomForwardPass() {
    m_addMobjSubscription.unsubscribe();
    m_removeMobjSubscription.unsubscribe();
}

void DoomForwardPass::resize(glm::vec2 res) {
    auto device = App::get()->getDeviceManager()->getDevice();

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
}

void DoomForwardPass::draw(const DoomRenderContext& ctx, std::span<std::shared_ptr<DoomMesh>> meshes) {
    nvrhi::ICommandList* cmd = ctx.m_cmd;
    if (settings::get("video.clear_screen", false)) {
        nvrhi::utils::ClearColorAttachment(cmd, m_framebuffer, 0, nvrhi::Color(0, 0, 0, 1));
    }
    nvrhi::utils::ClearDepthStencilAttachment(cmd, m_framebuffer, 0.0f, 0);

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
        if (mesh->getKind() <= DoomMesh::Kind::Ceiling) {
            state.pipeline = m_pipeline;
        } else {
            state.pipeline = m_skyPipeline;
        }

        state.vertexBuffers = {{mesh->getVertexBuffer(), 0, 0}};
        state.indexBuffer = {mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
        cmd->setGraphicsState(state);

        DoomPushConstants pc = {(uint32_t)mesh->getKind()};
        cmd->setPushConstants(&pc, sizeof(DoomPushConstants));

        nvrhi::DrawArguments args;
        args.setVertexCount(mesh->getIndexBuffer()->getDesc().byteSize / sizeof(uint32_t));
        cmd->drawIndexed(args);
    }

    state = nvrhi::GraphicsState();
    viewport = fbi.getViewport();
    viewport.maxY -= (fbi.height - r->getViewHeight()) / 2.f;
    state.viewport.addViewport(viewport);
    state.viewport.addScissorRect({0, (int)fbi.width, 0, r->getViewHeight()});
    state.framebuffer = m_framebuffer;

    for (auto& group : m_groups) {
        group.draw(cmd, state);
    }

    drawPsprites(ctx.m_cmd, ctx.m_paused);
}

void DoomForwardPass::drawPsprites(nvrhi::ICommandList* cmd, bool paused) {
    if (!m_game->m_playerInfo[m_game->m_displayPlayer].m_inGame) return;
    Player& player = m_game->m_players[m_game->m_displayPlayer];

    m_realFrame = (!m_game->m_movementSmooth) || (m_game->m_gameTic > m_savedGametic);
    if (m_realFrame) {
        m_savedGametic = m_game->m_gameTic;
    }

    auto device = App::get()->getDeviceManager()->getDevice();
    auto& sprites = WadManager::get()->getSprites();

    cmd->clearState();

    nvrhi::DrawArguments args;
    args.setVertexCount(6);

    const nvrhi::FramebufferInfoEx& fbi = m_framebuffer->getFramebufferInfo();
    int centerX = fbi.width / 2;
    int centerY = fbi.height / 2;
    Fixed centerXFrac = centerX << FRACBITS;
    Fixed centerYFrac = centerY << FRACBITS;
    int wideCenterX;
    int cHeight;

    Renderer* r = App::get()->getRenderer();

    if (r->isTallScreen()) {
        wideCenterX = centerX;
        cHeight = fbi.height * r->getRatioMultiplier() / r->getRatioScale();
    } else {
        wideCenterX = centerX * r->getRatioMultiplier() / r->getRatioScale();
        cHeight = fbi.height;
    }

    Fixed pspritexscale = (wideCenterX << FRACBITS) / 160;
    float pspriteXScaleF = (float)wideCenterX / 160.0f;
    float pspriteYScaleF = (float)cHeight / 200.0f;

    for (auto& psp : player.psprites) {
        if (!psp.state) continue;
        Spritenum num = psp.state->m_sprite;

        SpriteDef& def = m_game->m_spriteDefs.at(num);
        SpriteFrame& frame = def.m_spriteFrames.at(psp.state->m_frame & FF_FRAMEMASK);

        uint32_t idx = frame.m_idx[0];
        auto& entry = sprites[idx];

        Fixed pspSx = psp.sx;
        Fixed pspSy = psp.sy;
        Fixed tx = pspSx - 160 * FRACUNIT;
        tx -= entry.m_patch->m_leftOffset << FRACBITS;

        int x1 = (centerXFrac + Fixed::mul(tx, pspritexscale)) >> FRACBITS;
        if (x1 > r->getViewWidth()) continue;
        x1 = x1 < 0 ? 0 : x1;
        Fixed textureMid = (100 << FRACBITS) - (pspSy - (entry.m_patch->m_topOffset << FRACBITS));

        if (m_game->m_movementSmooth && !paused) {
            if (m_realFrame) {
                m_pspInterpolate.x1 = m_pspInterpolate.x1_prev;
                m_pspInterpolate.texturemid = m_pspInterpolate.texturemid_prev;
            }

            m_pspInterpolate.x1_prev = x1;
            m_pspInterpolate.texturemid_prev = textureMid;

            if (m_game->m_playManager.m_levelTime > 1) {
                if (idx == m_pspInterpolate.lump) {
                    x1 = m_pspInterpolate.x1 + Fixed::mul(m_game->m_ticVars.frac, (x1 - m_pspInterpolate.x1));
                    textureMid = m_pspInterpolate.texturemid +
                        Fixed::mul(m_game->m_ticVars.frac, (textureMid - m_pspInterpolate.texturemid));
                } else {
                    m_pspInterpolate.x1 = x1;
                    m_pspInterpolate.texturemid = textureMid;
                    m_pspInterpolate.lump = idx;
                }
            }
        } else if (paused) {
            m_pspInterpolate.x1 = x1;
            m_pspInterpolate.texturemid = textureMid;
            m_pspInterpolate.x1_prev = x1;
            m_pspInterpolate.texturemid_prev = textureMid;
        }

        auto viewport = fbi.getViewport();
        viewport.maxY -= (fbi.height - r->getViewHeight()) / 2.f;

        float vx1 = x1;
        float vx2 = std::roundf(x1 + entry.m_texture->getWidth() * pspriteXScaleF);
        float vy1 = std::roundf(r->getViewHeight() / 2.0 - textureMid * pspriteYScaleF / FRACUNIT);
        float vy2 = std::roundf(vy1 + entry.m_texture->getHeight() * pspriteYScaleF);
        auto toNdcX = [&](float x) { return (x / viewport.width()) * 2.0f - 1.0f; };
        auto toNdcY = [&](float y) { return 1.0f - (y / viewport.height()) * 2.0f; };

        nvrhi::GraphicsState state;
        state.viewport.addViewport(viewport);
        state.viewport.addScissorRect({0, (int)fbi.width, 0, r->getViewHeight()});
        state.framebuffer = m_framebuffer;

        state.pipeline = m_pspritePipeline;
        state.vertexBuffers = {{m_mesh.getVertexBuffer(), 0, 0}};
        state.indexBuffer = {m_mesh.getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
        state.bindings = {m_pspriteBindingSet, WadManager::get()->getSpriteTable()};
        cmd->setGraphicsState(state);

        float seedF = -2.f;
        if (player.powers[pw_invisibility] > 4 * 32 || player.powers[pw_invisibility] & 8) {
            constexpr int factor = 1103515245;
            int seed = 0xD00D;
            seed = seed * factor + m_game->m_gameTic;
            seed = seed * factor + (-1);
            seed *= factor;
            seedF = float(seed) / float(INT_MAX);
        }
        PspritePushConstants pc{{toNdcX(vx1), toNdcX(vx2), toNdcY(vy1), toNdcY(vy2)},
                                idx,
                                player.mo->subsector->sector->m_sectorIndex,
                                0,
                                seedF};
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
    auto makeGroups = [&](auto range, bool fuzzy) {
        InstanceGroup group(m_sectorBuffer, game, set, fuzzy);

        for (doom::Mobj* mobj : range) {
            if (mobj->isInvisible()) continue;
            group.m_mobjData.push_back(&mobj->m_gpuData);

            if (group.m_mobjData.size() == InstanceGroup::INSTANCE_SIZE) {
                m_groups.push_back(std::move(group));
                group = InstanceGroup(m_sectorBuffer, game, set, fuzzy);
            }
        }

        if (!group.m_mobjData.empty()) {
            m_groups.push_back(std::move(group));
        }
    };
    auto noFuzzy = mobjs | std::views::filter([](doom::Mobj* mobj) { return !(mobj->flags & MF_SHADOW); });
    auto fuzzy = mobjs | std::views::filter([](doom::Mobj* mobj) { return mobj->flags & MF_SHADOW; });
    makeGroups(noFuzzy, false);
    makeGroups(fuzzy, true);

    m_groups.push_back(InstanceGroup(m_sectorBuffer, game, set, false));
    m_groups.push_back(InstanceGroup(m_sectorBuffer, game, set, true));

    for (auto& group : m_groups) group.resize();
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
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(4))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(5));

        setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(DoomPushConstants)));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_sectorBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(2, m_sidedefBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getPalettesTexture()->getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(4, WadManager::get()->getColormapTexture()->getHandle()));
        setDesc.addItem(
            nvrhi::BindingSetItem::StructuredBuffer_SRV(5, WadManager::get()->getTextureInfo().getHandle()));

        m_sceneBindingSet = deviceManager->getDevice()->createBindingSet(
            setDesc, deviceManager->getDevice()->createBindingLayout(layoutDesc));
    }

    {
        nvrhi::BindingLayoutDesc layoutDesc;
        nvrhi::BindingSetDesc setDesc;

        layoutDesc.setVisibility(nvrhi::ShaderType::All)
            .addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
            .addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(PspritePushConstants)))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(3))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(4));

        setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(PspritePushConstants)));
        setDesc.addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(1, m_sectorBuffer.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(2, WadManager::get()->getPalettesTexture()->getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(3, WadManager::get()->getColormapTexture()->getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::Texture_SRV(4, WadManager::get()->getFuzzyTexture()->getHandle()));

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
        pDesc.renderState.depthStencilState.setDepthFunc(nvrhi::ComparisonFunc::Greater);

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
        pDesc.renderState.depthStencilState.setDepthFunc(nvrhi::ComparisonFunc::GreaterOrEqual);

        m_skyPipeline = device->createGraphicsPipeline(pDesc, fbInfo);
    }

    {
        nvrhi::InputLayoutHandle inputLayout =
            device->createInputLayout(::Vertex::attributes.data(),
                                      uint32_t(::Vertex::attributes.size()),
                                      Shaders::getPspriteVertexShader()->getHandle());

        nvrhi::GraphicsPipelineDesc pDesc = base;
        pDesc.bindingLayouts.push_back(m_pspriteBindingSet->getLayout());
        pDesc.bindingLayouts.push_back(WadManager::get()->getSpriteTable()->getLayout());
        pDesc.setInputLayout(inputLayout)
            .setVertexShader(Shaders::getPspriteVertexShader()->getHandle())
            .setPixelShader(Shaders::getPspritePixelShader()->getHandle());
        pDesc.renderState.depthStencilState.setDepthFunc(nvrhi::ComparisonFunc::Greater);
        pDesc.renderState.blendState.setRenderTarget(0,
                                                     nvrhi::BlendState::RenderTarget()
                                                         .enableBlend()
                                                         .setSrcBlend(nvrhi::BlendFactor::SrcAlpha)
                                                         .setDestBlend(nvrhi::BlendFactor::InvSrcAlpha)
                                                         .setSrcBlendAlpha(nvrhi::BlendFactor::One)
                                                         .setDestBlendAlpha(nvrhi::BlendFactor::InvSrcAlpha)
                                                         .setBlendOp(nvrhi::BlendOp::Add)
                                                         .setBlendOpAlpha(nvrhi::BlendOp::Add));

        m_pspritePipeline = device->createGraphicsPipeline(pDesc, fbInfo);
    }
}