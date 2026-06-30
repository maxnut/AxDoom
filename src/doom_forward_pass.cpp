#include "doom_forward_pass.hpp"
#include "doom/fixed.hpp"
#include "doom/player.hpp"
#include "doom_vertex.hpp"
#include "engine/core/app.hpp"
#include "engine/core/device_manager.hpp"
#include "engine/render/mesh.hpp"
#include "instance_group.hpp"
#include "nvrhi/nvrhi.h"
#include "nvrhi/utils.h"
#include "shaders.hpp"
#include <algorithm>

using namespace doom;

struct DoomPushConstants {
    uint32_t kind;
};

struct PspritePushConstants {
    glm::vec4 position;
    uint32_t texture;
    uint32_t sector;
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

    game->m_addMobjCallback = [&](Mobj* mobj) {
        m_groups.back().m_mobjs.push_back({mobj});
        m_groups.back().m_instances.emplace_back();
    };

    game->m_removeMobjCallback = [&](Mobj* mobj) {
        for (auto rit = m_groups.rbegin(); rit != m_groups.rend(); rit++) {
            auto& group = *rit;

            auto it = std::find_if(
                group.m_mobjs.begin(), group.m_mobjs.end(), [mobj](MobjData& data) { return data.m_mobj == mobj; });
            if (it != group.m_mobjs.end()) {
                int64_t index = std::distance(group.m_mobjs.begin(), it);
                group.m_mobjs.erase(group.m_mobjs.begin() + index);
                group.m_instances.erase(group.m_instances.begin() + index);
                break;
            }
        }
    };
}

DoomForwardPass::~DoomForwardPass() {
    m_game->m_addMobjCallback = nullptr;
    m_game->m_removeMobjCallback = nullptr;
}

// DWF 2012-05-10
// Euclid's algorithm to find the greatest common divisor.
static uint32_t gcd(uint32_t n, uint32_t d) {
    return (d ? gcd(d, n % d) : n);
}

// DWF 2012-05-10
// Reduce aspect ratio fractions to make the log messages nicer.  Even if
// integer math were still being used for FPS scaling, this would not
// necessarily speed it up, but it does no harm.
// Order of parameters (numerator, denominator) doesn't matter.
static void reduceFraction(uint32_t& num1, uint32_t& num2) {
    uint32_t g = gcd(num1, num2);
    num1 /= g;
    num2 /= g;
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

    m_ratioMultiplier = res.x;
    m_ratioScale = res.y;
    reduceFraction(m_ratioMultiplier, m_ratioScale);

    if (res.y == 200 || res.y == 400) {
        m_ratioMultiplier = res.x * 5;
        m_ratioScale = res.y * 6;
        reduceFraction(m_ratioMultiplier, m_ratioScale);
    }

    std::swap(m_ratioMultiplier, m_ratioScale);
    m_ratioMultiplier *= 4;
    m_ratioScale *= 3;
    reduceFraction(m_ratioMultiplier, m_ratioScale);
    m_tallScreen = m_ratioScale < m_ratioMultiplier;

    if (m_tallScreen) {
        float ratioQuotient = (float)m_ratioMultiplier / m_ratioScale;
        float ratioPercentage = (ratioQuotient - 1) * 100.0;
        m_pspriteOffset = (int)(ratioPercentage * doom::FRACUNIT);

        std::swap(m_ratioMultiplier, m_ratioScale);
    } else {
        m_pspriteOffset = 0;
    }

    if (m_tallScreen) {
        m_wideWidth = res.x;
        m_wideHeight = res.y * m_ratioMultiplier / m_ratioScale;
    } else {
        m_wideWidth = res.x * m_ratioMultiplier / m_ratioScale;
        m_wideHeight = res.y;
    }

    m_wideWidth = std::max(1, m_wideWidth);
    m_wideHeight = std::max(1, m_wideHeight);
}

void DoomForwardPass::draw(const DoomRenderContext& ctx) {
    nvrhi::ICommandList* cmd = ctx.m_cmd;
    nvrhi::utils::ClearColorAttachment(cmd, m_framebuffer, 0, nvrhi::Color(0, 0, 0, 1));
    nvrhi::utils::ClearDepthStencilAttachment(cmd, m_framebuffer, 1.0f, 0);

    nvrhi::GraphicsState state;
    state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
    state.framebuffer = m_framebuffer;

    for (auto& mesh : ctx.m_meshes) {
        if (mesh->getKind() <= DoomMesh::Kind::Ceiling) {
            state.pipeline = m_pipeline;
        } else {
            state.pipeline = m_skyPipeline;
        }

        state.vertexBuffers = {{mesh->getVertexBuffer(), 0, 0}};
        state.indexBuffer = {mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
        state.bindings = {m_sceneBindingSet, WadManager::get()->getTextureTable()};
        cmd->setGraphicsState(state);

        DoomPushConstants pc = {(uint32_t)mesh->getKind()};
        cmd->setPushConstants(&pc, sizeof(DoomPushConstants));

        nvrhi::DrawArguments args;
        args.setVertexCount(mesh->getIndexBuffer()->getDesc().byteSize / sizeof(uint32_t));
        cmd->drawIndexed(args);
    }

    state = nvrhi::GraphicsState();
    state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
    state.framebuffer = m_framebuffer;

    for (auto& group : m_groups) {
        group.draw(cmd, state);
    }

    drawPsprites(ctx.m_cmd);
}

void DoomForwardPass::drawPsprites(nvrhi::ICommandList* cmd) {
    Player* player = m_game->m_playerInfo[m_game->m_displayPlayer].m_player;

    if (!player)
        return;

    Game* game = player->getGame();

    m_realFrame = (!game->m_movementSmooth) || (game->m_gameTic > m_savedGametic);
    if (m_realFrame) {
        m_savedGametic = game->m_gameTic;
    }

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

    if (m_tallScreen) {
        wideCenterX = centerX;
        cHeight = fbi.height * m_ratioMultiplier / m_ratioScale;
    } else {
        wideCenterX = centerX * m_ratioMultiplier / m_ratioScale;
        cHeight = fbi.height;
    }

    Fixed pspritexscale = (wideCenterX << FRACBITS) / 160;
    float pspriteXScaleF = (float)wideCenterX / 160.0f;
    float pspriteYScaleF = (float)cHeight / 200.0f;

    for (auto& psp : player->psprites) {
        if (!psp.state)
            continue;
        Spritenum num = psp.state->m_sprite;

        // SpriteDef& def = game->m_spriteDefs[num];
        // SpriteFrame& frame = def.m_spriteFrames[psp.state->m_frame & FF_FRAMEMASK];
        SpriteDef& def = game->m_spriteDefs.at(num);
        SpriteFrame& frame = def.m_spriteFrames.at(psp.state->m_frame & FF_FRAMEMASK);

        uint32_t idx = frame.m_idx[0];
        auto& entry = sprites[idx];

        Fixed pspSx = psp.sx;
        Fixed pspSy = psp.sy;
        Fixed tx = pspSx - 160 * FRACUNIT;
        tx -= entry.m_patch->m_leftOffset << FRACBITS;

        int x1 = (centerXFrac + Fixed::mul(tx, pspritexscale)) >> FRACBITS;
        if (x1 > fbi.width)
            continue;
        x1 = x1 < 0 ? 0 : x1;
        Fixed textureMid = (100 << FRACBITS) - (pspSy - (entry.m_patch->m_topOffset << FRACBITS));

        if (game->m_movementSmooth) {
            if (m_realFrame) {
                m_pspInterpolate.x1 = m_pspInterpolate.x1_prev;
                m_pspInterpolate.texturemid = m_pspInterpolate.texturemid_prev;
            }

            m_pspInterpolate.x1_prev = x1;
            m_pspInterpolate.texturemid_prev = textureMid;

            if (game->m_playManager.m_levelTime > 1) {
                if (idx == m_pspInterpolate.lump) {
                    x1 = m_pspInterpolate.x1 + Fixed::mul(game->m_ticVars.frac, (x1 - m_pspInterpolate.x1));
                    textureMid = m_pspInterpolate.texturemid +
                        Fixed::mul(game->m_ticVars.frac, (textureMid - m_pspInterpolate.texturemid));
                } else {
                    m_pspInterpolate.x1 = x1;
                    m_pspInterpolate.texturemid = textureMid;
                    m_pspInterpolate.lump = idx;
                }
            }
        }

        float vx1 = x1;
        float vx2 = std::roundf(x1 + entry.m_texture->getWidth() * pspriteXScaleF);
        float vy1 = std::roundf(fbi.height / 2.0 - textureMid * pspriteYScaleF / FRACUNIT);
        float vy2 = std::roundf(vy1 + entry.m_texture->getHeight() * pspriteYScaleF);
        auto toNdcX = [&](float x) { return (x / fbi.width) * 2.0f - 1.0f; };
        auto toNdcY = [&](float y) { return 1.0f - (y / fbi.height) * 2.0f; };
        nvrhi::GraphicsState state;
        state.viewport.addViewportAndScissorRect(m_framebuffer->getFramebufferInfo().getViewport());
        state.framebuffer = m_framebuffer;

        state.pipeline = m_pspritePipeline;
        state.vertexBuffers = {{s_mesh->getVertexBuffer(), 0, 0}};
        state.indexBuffer = {s_mesh->getIndexBuffer(), nvrhi::Format::R32_UINT, 0};
        state.bindings = {m_pspriteBindingSet, WadManager::get()->getSpriteTable()};
        cmd->setGraphicsState(state);

        PspritePushConstants pc{
            {toNdcX(vx1), toNdcX(vx2), toNdcY(vy1), toNdcY(vy2)}, idx, player->subsector->sector->m_sectorIndex};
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
            .addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(PspritePushConstants)))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(1))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(3));

        setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()));
        setDesc.addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(PspritePushConstants)));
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
            device->createInputLayout(::Vertex::attributes.data(),
                                      uint32_t(::Vertex::attributes.size()),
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