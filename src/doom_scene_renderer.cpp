#include "doom_scene_renderer.hpp"
#include "doom_forward_pass.hpp"
#include "app.hpp"
#include "doom_transparency_pass.hpp"
#include "engine/render/vertex.hpp"
#include "utils.hpp"
#include "doom/game.hpp"
#include "wad_manager.hpp"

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
Texture2D g_accum : register(t1);
Texture2D g_reveal : register(t2);
SamplerState g_sampler : register(s0);

void PSMain(
	in float4 i_pos : SV_Position,
	in float2 i_uv : TEXCOORD0,
	out float4 o_col : SV_Target0
) {
    float4 accum = g_accum.Sample(
        g_sampler,
        i_uv
    );

    float reveal = g_reveal.Sample(
        g_sampler,
        i_uv
    );

    float3 transparentColor = 0;

    if (accum.a > 0.00001)
    {
        transparentColor =
            accum.rgb / accum.a;
    }

    float transparentAlpha =
        1.0 - reveal;

    float4 opaque =
        g_texture.Sample(
            g_sampler,
            i_uv
        );

    float3 color =
        transparentColor * transparentAlpha +
        opaque.rgb * (1.0 - transparentAlpha);

    const float gamma = 1.1f;
    const float brightness = 1.0f;
    const float contrast = 1.0f;
    const float saturation = 1.0f;

    color *= brightness;
    color = (color - 0.5) * contrast + 0.5;
    float luminance = dot(color, float3(0.299, 0.587, 0.114));
    color = lerp(luminance.xxx, color, saturation);

    color = pow(max(color, 0.0), 1.0 / gamma);

    o_col = float4(color, 1.f);
}
)";

DoomSceneRenderer::DoomSceneRenderer(const std::vector<doom::Mobj*>& mobjs,
                                     std::vector<std::shared_ptr<DoomMesh>> meshes,
                                     doom::Game* game,
                                     Buffer sectorBuffer,
                                     Buffer sidedefBuffer)
    : m_game(game) {
    DeviceManager* deviceManager = App::get()->getDeviceManager();
    AssetManager* assetManager = App::get()->getAssetManager();

    m_sceneConstants = utils::getConstantBuffer(deviceManager, sizeof(SceneConstants));
    m_pass = std::make_unique<DoomForwardPass>(mobjs, game, m_sceneConstants, sectorBuffer, sidedefBuffer);
    m_tranPass = std::make_unique<DoomTransparencyPass>(m_sceneConstants, sectorBuffer, sidedefBuffer);
    m_vs = assetManager->getShaderFromCode(s_shader, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    m_ps = assetManager->getShaderFromCode(s_shader, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);

    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.setVisibility(nvrhi::ShaderType::All)
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
        .addItem(nvrhi::BindingLayoutItem::Texture_SRV(2))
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
    m_meshes = std::move(meshes);
    auto it = std::find_if(
        m_meshes.begin(), m_meshes.end(), [](auto& m) { return m->getKind() == DoomMesh::Kind::TranWall; });
    m_firstTranIndex = std::distance(m_meshes.begin(), it);
    m_totalTran = std::distance(it, m_meshes.end());

    resize({100, 100});
}

void DoomSceneRenderer::resize(const glm::vec2& size) {
    m_pass->resize(size);
    m_tranPass->resize(size, m_pass->getDepth());

    auto deviceManager = App::get()->getDeviceManager();
    auto device = deviceManager->getDevice();

    auto sampler = deviceManager->getDevice()->createSampler(
        nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::Wrap).setAllFilters(false));
    auto setDesc = nvrhi::BindingSetDesc()
                       .addItem(nvrhi::BindingSetItem::Sampler(0, sampler))
                       .addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_pass->getOutput()))
                       .addItem(nvrhi::BindingSetItem::Texture_SRV(1, m_tranPass->getAccum()))
                       .addItem(nvrhi::BindingSetItem::Texture_SRV(2, m_tranPass->getReveal()));
    m_set = deviceManager->getDevice()->createBindingSet(setDesc, m_gPipeline->getDesc().bindingLayouts.at(0));
}

static uint32_t getColormap(doom::Player& player) {
    return player.fixedcolormap =
               (player.powers[doom::pw_invulnerability] > 4 * 32 || player.powers[doom::pw_invulnerability] & 8)
        ? 32
        : player.powers[doom::pw_infrared] > 4 * 32 || player.powers[doom::pw_infrared] & 8;
}

void DoomSceneRenderer::draw(Camera& camera, bool paused) {
    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();

    m_renderContext.m_camera = camera;
    m_renderContext.m_cmd = cmd;
    m_renderContext.m_paused = paused;

    SceneConstants con;
    con.m_view = camera.m_view;
    con.m_projection = camera.m_proj;
    con.m_position = camera.m_cameraPosition;
    con.m_right = camera.m_cameraRight;
    con.m_palette = getPalette(paused);
    con.m_extraLight = m_game->m_players[m_game->m_displayPlayer].extralight << 4;
    con.m_colormapOverride = getColormap(m_game->m_players[m_game->m_displayPlayer]);
    m_sceneConstants.write(cmd, &con);

    m_pass->draw(m_renderContext, {m_meshes.data(), m_firstTranIndex});
    m_tranPass->draw(m_renderContext, {m_meshes.data() + m_firstTranIndex, m_totalTran});

    cmd->clearState();
    nvrhi::GraphicsState state;
    state.pipeline = m_gPipeline;
    state.bindings = {m_set};

    Renderer* r = App::get()->getRenderer();
    auto fb = r->getFramebuffer();

    state.viewport.addViewport(fb->getFramebufferInfo().getViewport());
    state.viewport.addScissorRect({0, (int)fb->getFramebufferInfo().width, 0, r->getViewHeight()});
    state.framebuffer = fb;
    r->drawFullScreenQuad(state);
}

uint32_t DoomSceneRenderer::getPalette(bool paused) {
    using namespace doom;
    // Palette indices.
    // For damage/bonus red-/gold-shifts
    constexpr int STARTREDPALS = 1;
    constexpr int STARTBONUSPALS = 9;
    constexpr int NUMREDPALS = 8;
    constexpr int NUMBONUSPALS = 4;
    // Radiation suit, green shift.
    constexpr int RADIATIONPAL = 13;

    Player& plyr = m_game->m_players[m_game->m_displayPlayer];
    uint32_t palette = 0;
    int cnt = plyr.damagecount;

    if (plyr.powers[pw_strength]) {
        // slowly fade the berzerk out
        int bzc = 12 - (plyr.powers[pw_strength] >> 6);
        if (bzc > cnt) cnt = bzc;
    }

    if (cnt) {
        // In Chex Quest, the player never sees red.  Instead, the
        // radiation suit palette is used to tint the screen green,
        // as though the player is being covered in goo by an
        // attacking flemoid.
        if (WadManager::get()->getMission() == Mission::tc_chex) {
            palette = RADIATIONPAL;
        } else {
            palette = (cnt + 7) >> 3;
            if (palette >= NUMREDPALS) palette = NUMREDPALS - 1;

            /* cph 2006/08/06 - if in the menu, reduce the red tint - navigating to
            * load a game can be tricky if the screen is all red */
            if (paused) palette >>= 1;

            palette += STARTREDPALS;
        }
    } else if (plyr.bonuscount) {
        palette = (plyr.bonuscount + 7) >> 3;
        if (palette >= NUMBONUSPALS) palette = NUMBONUSPALS - 1;
        palette += STARTBONUSPALS;
    } else if ((plyr.powers[pw_ironfeet] > 4 * 32 || plyr.powers[pw_ironfeet] & 8)) {
        palette = RADIATIONPAL;
    }

    return palette;
}