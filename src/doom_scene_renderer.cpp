#include "doom_scene_renderer.hpp"
#include "doom_forward_pass.hpp"
#include "doom_layer.hpp"
#include "engine/core/app.hpp"
#include "engine/render/vertex.hpp"
#include "utils.hpp"
#include "nvrhi/utils.h"

static std::string s_shader = R"(
void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0
) {
    o_pos = float4(i_pos, 1);
    o_uv = i_uv;
}

Texture2D g_texture : register(t0);
SamplerState g_sampler : register(s0);

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
	out float4 o_col : SV_Target0
) {
    float4 color = g_texture.Sample(g_sampler, i_uv);
    const float gamma = 1.1f;
    const float brightness = 1.0f;
    const float contrast = 1.0f;
    const float saturation = 1.0f;

    color.rgb *= brightness;
    color.rgb = (color.rgb - 0.5) * contrast + 0.5;
    float luminance = dot(color.rgb, float3(0.299, 0.587, 0.114));
    color.rgb = lerp(luminance.xxx, color.rgb, saturation);

    color.rgb = pow(max(color.rgb, 0.0), 1.0 / gamma);

    o_col = color;
}
)";

DoomSceneRenderer::DoomSceneRenderer(std::vector<std::shared_ptr<DoomMesh>> meshes, DoomLayer& doomLayer)
    : m_doomLayer(doomLayer) {
    DeviceManager* deviceManager = App::get()->getDeviceManager();
    AssetManager* assetManager = App::get()->getAssetManager();

    m_sceneConstants = deviceManager->getConstantBuffer(sizeof(SceneConstants));
    m_pass =
        std::make_unique<DoomForwardPass>(m_sceneConstants,
                                          doomLayer.m_sectorBuffer,
                                          doomLayer.m_sidedefBuffer,
                                          doomLayer.m_game->m_playerInfo[doomLayer.m_game->m_displayPlayer].m_player);
    m_vs = assetManager->getShaderFromCode(s_shader, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    m_ps = assetManager->getShaderFromCode(s_shader, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);

    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.setVisibility(nvrhi::ShaderType::All)
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
        .addItem(nvrhi::BindingLayoutItem::Sampler(0));

    nvrhi::InputLayoutHandle inputLayout = deviceManager->getDevice()->createInputLayout(
        Vertex::attributes.data(), uint32_t(Vertex::attributes.size()), m_vs->getHandle());

    nvrhi::GraphicsPipelineDesc desc;
    desc.setPrimType(nvrhi::PrimitiveType::TriangleList);
    desc.renderState.depthStencilState.disableDepthWrite();
    desc.renderState.depthStencilState.disableDepthTest();
    desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
    desc.addBindingLayout(deviceManager->getDevice()->createBindingLayout(layoutDesc));
    desc.setInputLayout(inputLayout).setVertexShader(m_vs->getHandle()).setPixelShader(m_ps->getHandle());

    m_gPipeline = deviceManager->getDevice()->createGraphicsPipeline(
        desc, App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo());

    std::sort(meshes.begin(), meshes.end(), [](auto& a, auto& b) { return a->getKind() < b->getKind(); });
    m_renderContext.m_meshes = std::move(meshes);

    resize({100, 100});
}

void DoomSceneRenderer::resize(const glm::vec2& size) {
    m_pass->resize(size);

    auto deviceManager = App::get()->getDeviceManager();
    auto device = deviceManager->getDevice();

    auto sampler = deviceManager->getDevice()->createSampler(
        nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::Wrap).setAllFilters(true));
    auto setDesc = nvrhi::BindingSetDesc()
                       .addItem(nvrhi::BindingSetItem::Sampler(0, sampler))
                       .addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_pass->getOutput()));
    m_set = deviceManager->getDevice()->createBindingSet(setDesc, m_gPipeline->getDesc().bindingLayouts.at(0));

    nvrhi::TextureDesc texDesc;
    texDesc.setDimension(nvrhi::TextureDimension::Texture2D)
        .setWidth(size.x)
        .setHeight(size.y)
        .setSampleCount(1)
        .setIsRenderTarget(true)
        .enableAutomaticStateTracking(nvrhi::ResourceStates::RenderTarget)
        .setKeepInitialState(true);
}

void DoomSceneRenderer::draw(Camera& camera) {
    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();

    m_renderContext.m_camera = camera;
    m_renderContext.m_cmd = cmd;

    // for (auto& mesh : m_renderContext.m_meshes) {
    //     float maxDelta = 0;
    //     float minDelta = 0;

    //     for (uint32_t sectorIdx : mesh->getSectors()) {
    //         auto& sector = m_doomLayer.m_sectorData[sectorIdx];
    //         float delta = 0;
    //         if (mesh->getKind() == DoomMesh::Kind::Floor) {
    //             delta = sector.m_floorHeight - sector.m_baseFloorHeight;
    //         } else if (mesh->getKind() == DoomMesh::Kind::Ceiling) {
    //             delta = sector.m_ceilingHeight - sector.m_baseCeilingHeight;
    //         }
    //         maxDelta = std::max(maxDelta, delta);
    //         minDelta = std::min(minDelta, delta);
    //     }

    //     if (maxDelta != 0 || minDelta != 0) {
    //         entry.m_bounds.m_transformedMax.y += maxDelta;
    //         entry.m_bounds.m_transformedMin.y += minDelta;
    //     }
    // }

    SceneConstants con;
    con.m_view = camera.m_view;
    con.m_projection = camera.m_proj;
    con.m_position = camera.m_cameraPosition;
    con.m_right = camera.m_cameraRight;
    con.m_palette = getPalette();
    con.m_extraLight = m_doomLayer.m_game->m_playerInfo[m_doomLayer.m_game->m_displayPlayer].m_player->extralight << 4;
    m_sceneConstants.write(cmd, &con);

    m_pass->draw(m_renderContext);

    cmd->clearState();
    nvrhi::GraphicsState state;
    state.pipeline = m_gPipeline;
    state.bindings = {m_set};

    auto fb = App::get()->getRenderer()->getFramebuffer();
    nvrhi::utils::ClearColorAttachment(cmd, fb, 0, nvrhi::Color(0, 0, 0, 1));
    state.viewport.addViewportAndScissorRect(fb->getFramebufferInfo().getViewport());
    state.framebuffer = fb;
    utils::drawFullScreenQuad(cmd, state);
}

uint32_t DoomSceneRenderer::getPalette() {
    using namespace doom;
    // Palette indices.
    // For damage/bonus red-/gold-shifts
    constexpr int STARTREDPALS = 1;
    constexpr int STARTBONUSPALS = 9;
    constexpr int NUMREDPALS = 8;
    constexpr int NUMBONUSPALS = 4;
    // Radiation suit, green shift.
    constexpr int RADIATIONPAL = 13;

    Player* plyr = m_doomLayer.m_game->m_playerInfo[m_doomLayer.m_game->m_displayPlayer].m_player;
    uint32_t palette = 0;
    // int cnt = dsda_PainPalette() ? plyr->damagecount : 0;
    int cnt = plyr->damagecount;

    // if (dsda_PowerPalette() && plyr->powers[pw_strength]) {
    if (plyr->powers[pw_strength]) {
        // slowly fade the berzerk out
        int bzc = 12 - (plyr->powers[pw_strength] >> 6);
        if (bzc > cnt)
            cnt = bzc;
    }

    if (cnt) {
        // In Chex Quest, the player never sees red.  Instead, the
        // radiation suit palette is used to tint the screen green,
        // as though the player is being covered in goo by an
        // attacking flemoid.
        if (m_doomLayer.m_game->m_mission == Mission::tc_chex) {
            palette = RADIATIONPAL;
        } else {
            palette = (cnt + 7) >> 3;
            if (palette >= NUMREDPALS)
                palette = NUMREDPALS - 1;

            /* cph 2006/08/06 - if in the menu, reduce the red tint - navigating to
         * load a game can be tricky if the screen is all red */
            // if (menuactive) TODO menu
            //     palette >>= 1;

            palette += STARTREDPALS;
        }
        // } else if (dsda_BonusPalette() && plyr->bonuscount) {
    } else if (plyr->bonuscount) {
        palette = (plyr->bonuscount + 7) >> 3;
        if (palette >= NUMBONUSPALS)
            palette = NUMBONUSPALS - 1;
        palette += STARTBONUSPALS;
        // } else if (dsda_PowerPalette() && (plyr->powers[pw_ironfeet] > 4 * 32 || plyr->powers[pw_ironfeet] & 8))
    } else if ((plyr->powers[pw_ironfeet] > 4 * 32 || plyr->powers[pw_ironfeet] & 8)) {
        palette = RADIATIONPAL;
    }

    return palette;
}