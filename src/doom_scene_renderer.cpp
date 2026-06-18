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

    nvrhi::FramebufferInfo fbInfo;
    fbInfo.sampleCount = 1;
    fbInfo.sampleQuality = 0;
    fbInfo.addColorFormat(nvrhi::Format::RGBA8_UNORM);
    m_gPipeline = deviceManager->getDevice()->createGraphicsPipeline(desc, fbInfo);

    std::sort(meshes.begin(), meshes.end(), [](auto& a, auto& b){return a->getKind() < b->getKind();});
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

    texDesc.setFormat(nvrhi::Format::RGBA8_UNORM);
    m_out = device->createTexture(texDesc);

    nvrhi::FramebufferDesc fbDesc;
    fbDesc.addColorAttachment(m_out);
    m_fb = device->createFramebuffer(fbDesc);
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
    con.m_palette = 0;
    con.m_extraLight = m_doomLayer.m_game->m_playerInfo[m_doomLayer.m_game->m_displayPlayer].m_player->extralight << 4;
    m_sceneConstants.write(cmd, &con);

    m_pass->draw(m_renderContext);

    cmd->clearState();
    nvrhi::GraphicsState state;
    state.pipeline = m_gPipeline;
    state.bindings = {m_set};

    nvrhi::utils::ClearColorAttachment(cmd, m_fb, 0, nvrhi::Color(0, 0, 0, 1));
    state.viewport.addViewportAndScissorRect(m_fb->getFramebufferInfo().getViewport());
    state.framebuffer = m_fb;
    utils::drawFullScreenQuad(cmd, state);
}