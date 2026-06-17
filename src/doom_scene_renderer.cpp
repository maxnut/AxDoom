#include "doom_scene_renderer.hpp"
#include "doom_forward_pass.hpp"
#include "doom_layer.hpp"
#include "engine/core/app.hpp"
#include "engine/render/vertex.hpp"
#include "engine/utils.hpp"
#include "engine/world/scene.hpp"
#include "engine/world/components/mesh_renderer.hpp"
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

DoomSceneRenderer::DoomSceneRenderer(Scene& scene, DoomLayer& doomLayer)
    : m_scene(scene)
    , m_doomLayer(doomLayer) {
    DeviceManager* deviceManager = App::get()->getDeviceManager();
    AssetManager* assetManager = App::get()->getAssetManager();

    m_sceneConstants = deviceManager->getConstantBuffer(sizeof(SceneConstants));
    auto pass =
        std::make_unique<DoomForwardPass>(deviceManager,
                                          m_sceneConstants,
                                          doomLayer.m_sectorBuffer,
                                          doomLayer.m_sidedefBuffer,
                                          doomLayer.m_game->m_playerInfo[doomLayer.m_game->m_displayPlayer].m_player);
    m_pass = pass.get();
    m_renderGraph.addRenderPass(std::move(pass));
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

    scene.addComponentAddedCallback([&](Component* c) {
        if (auto* mr = dynamic_cast<MeshRenderer*>(c)) {
            m_meshRenderers.insert(mr);
        }
    });
    scene.addComponentRemovedCallback([&](Component* c) {
        if (auto* mr = dynamic_cast<MeshRenderer*>(c)) {
            m_meshRenderers.erase(mr);
        }
    });

    for (auto& go : scene.getGameObjects()) {
        for (auto& cmp : go->getComponents()) {
            if (auto* mr = dynamic_cast<MeshRenderer*>(cmp.get())) {
                m_meshRenderers.insert(mr);
            }
        }
    }

    resize({100, 100});
}

void DoomSceneRenderer::resize(const glm::vec2& size) {
    m_renderGraph.compile(size);

    auto deviceManager = App::get()->getDeviceManager();
    auto device = deviceManager->getDevice();

    auto sampler = deviceManager->getDevice()->createSampler(
        nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::Wrap).setAllFilters(true));
    auto setDesc = nvrhi::BindingSetDesc()
                       .addItem(nvrhi::BindingSetItem::Sampler(0, sampler))
                       .addItem(nvrhi::BindingSetItem::Texture_SRV(
                           0, m_renderGraph.getResource<nvrhi::ITexture*>("Custom_Output")));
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

void DoomSceneRenderer::draw() {
    assert(m_fb && m_out && m_scene.getCameras().size() > 0);

    const Camera& cam = *m_scene.getCameras().back();

    RenderRequest request;
    request.m_target = m_fb;
    request.m_scene = &m_renderScene;
    m_renderScene.m_camera = cam;

    bool needsSort = false;
    if (m_renderScene.m_entries.size() != m_meshRenderers.size()) {
        m_renderScene.m_entries.resize(m_meshRenderers.size());
        m_renderScene.m_sortedIndices.clear();
        for (size_t i = 0; i < m_meshRenderers.size(); i++) {
            m_renderScene.m_sortedIndices.push_back(i);
        }
        needsSort = true;
    }

    size_t i = 0;
    for (MeshRenderer* mr : m_meshRenderers) {
        RenderSceneEntry& entry = m_renderScene.m_entries[i++];

        auto& tr = mr->getGameObject()->getTransform();
        glm::mat4 mat = tr.getGlobalMatrix();
        DoomMesh* doomMesh = (DoomMesh*)mr->getMesh().get();

        entry.m_bounds = mr->getAABB();
        entry.m_mesh = mr->getMesh().get();
        entry.m_model = mat;
        entry.m_skip = !mr->isVisible();

        float maxDelta = 0;
        float minDelta = 0;

        for (uint32_t sectorIdx : doomMesh->getSectors()) {
            auto& sector = m_doomLayer.m_sectorData[sectorIdx];
            float delta = 0;
            if (doomMesh->getKind() == DoomMesh::Kind::Floor) {
                delta = sector.m_floorHeight - sector.m_baseFloorHeight;
            } else if (doomMesh->getKind() == DoomMesh::Kind::Ceiling) {
                delta = sector.m_ceilingHeight - sector.m_baseCeilingHeight;
            }
            maxDelta = std::max(maxDelta, delta);
            minDelta = std::min(minDelta, delta);
        }

        if (maxDelta != 0 || minDelta != 0) {
            entry.m_bounds.m_transformedMax.y += maxDelta;
            entry.m_bounds.m_transformedMin.y += minDelta;
        }
    }

    if (needsSort) {
        std::stable_sort(m_renderScene.m_sortedIndices.begin(),
                         m_renderScene.m_sortedIndices.end(),
                         [&](const uint64_t& a, const uint64_t& b) {
                             const auto& A = m_renderScene.m_entries[a];
                             const auto& B = m_renderScene.m_entries[b];
                             return std::tie(A.m_material, A.m_mesh) < std::tie(B.m_material, B.m_mesh);
                         });
    }

    // auto cmd = App::get()->getRenderer()->getCommandList();
    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();
    SceneConstants con;
    con.m_view = cam.m_view;
    con.m_projection = cam.m_proj;
    con.m_position = cam.m_cameraPosition;
    con.m_right = cam.m_cameraRight;
    con.m_palette = 0;
    m_sceneConstants.write(cmd, &con);

    RenderContext ctx{*request.m_scene, cmd};
    m_renderGraph.draw(ctx);

    cmd->clearState();
    nvrhi::GraphicsState state;
    state.pipeline = m_gPipeline;
    state.bindings = {m_set};

    nvrhi::utils::ClearColorAttachment(cmd, request.m_target, 0, nvrhi::Color(0, 0, 0, 1));
    state.viewport.addViewportAndScissorRect(request.m_target->getFramebufferInfo().getViewport());
    state.framebuffer = request.m_target;
    Utils::drawFullScreenQuad(cmd, state);
}