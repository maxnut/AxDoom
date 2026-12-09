#include "automap.hpp"
#include "app.hpp"
#include "doom/cheats_manager.hpp"
#include "doom/defs.hpp"
#include "doom/game.hpp"
#include "doom/map_format.hpp"
#include "doom/map_types.hpp"
#include "engine/render/vertex.hpp"
#include "font.hpp"
#include "glm/ext.hpp"
#include "glm/trigonometric.hpp"
#include "gui_renderer.hpp"
#include "nvrhi/nvrhi.h"
#include "shaders.hpp"
#include "utils.hpp"
#include "wad_manager.hpp"
#include <cmath>

using namespace doom;

static std::string s_clearShader = R"(
void VSMain(
	float3 i_pos : POSITION,
	out float4 o_pos : SV_Position
) {
    o_pos = float4(i_pos, 1.f);
}

void PSMain(
	in float4 i_pos : SV_Position,
	out float4 o_col : SV_Target0
) {
    o_col = float4(0.f, 0.f, 0.f, 1.f);
}
)";

static std::string s_shader = Shaders::getCodeHeader() + R"(
cbuffer SceneConstants : register(b0) {
    float4x4 viewProj;
};

struct PushConstants {
    float4x4 model;
};

DECLARE_PUSH_CONSTANTS(PushConstants, g_pc, 1, 0);

void VSMain(
	float2 i_pos : POSITION,
	float3 i_col : COLOR,
	out float4 o_pos : SV_Position,
    out float3 o_col : TEXCOORD0
) {
    o_pos = mul(viewProj, mul(g_pc.model, float4(i_pos, 0, 1)));
    o_col = i_col;
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float3 i_col : TEXCOORD0,
	out float4 o_col : SV_Target0
) {
    o_col = float4(i_col, 1.f);
}
)";

static std::string s_instanceShader = Shaders::getCodeHeader() + R"(
cbuffer SceneConstants : register(b0) {
    float4x4 viewProj;
};

struct InstanceData {
    float x;
    float y;
    float angle;
    float radius;
    float4 overrideColor;
};

StructuredBuffer<InstanceData> g_instanceData : register(t0);

void VSMain(
    float2 i_pos : POSITION,
    float3 i_col : COLOR,
    uint instanceID : SV_InstanceID,
    out float4 o_pos : SV_Position,
    out float4 o_col : TEXCOORD0
) {
    InstanceData data = g_instanceData[instanceID];

    float2 pos = i_pos * data.radius;

    float s = sin(data.angle);
    float c = cos(data.angle);

    pos = float2(
        pos.x * c - pos.y * s,
        pos.x * s + pos.y * c
    );

    pos += float2(data.x, data.y);

    o_pos = mul(viewProj, float4(pos, 0.0, 1.0));
    o_col = data.overrideColor;
}

void PSMain(
	in float4 i_pos : SV_Position,
	in float4 i_col : TEXCOORD0,
	out float4 o_col : SV_Target0
) {
    if(i_col.a == 0) discard;
    o_col = i_col;
}
)";

struct alignas(16) AutomapConstants {
    glm::mat4x4 m_viewProjection;
};

struct alignas(16) AutomapPushConstants {
    glm::mat4x4 m_model;
};

constexpr double TIMER = 0.1;

Automap::Automap(GUIRenderer& guiRenderer, Game* game, float zoom, glm::vec2 offset)
    : m_guiRenderer(guiRenderer)
    , m_game(game)
    , m_zoom(zoom)
    , m_offset(offset) {
    DeviceManager* deviceManager = App::get()->getDeviceManager();
    AssetManager* assetManager = App::get()->getAssetManager();
    auto vs = assetManager->getShaderFromCode(s_shader, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    auto ps = assetManager->getShaderFromCode(s_shader, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    auto cvs = assetManager->getShaderFromCode(s_clearShader, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    auto cps = assetManager->getShaderFromCode(s_clearShader, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    auto ivs = assetManager->getShaderFromCode(s_instanceShader, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    auto ips = assetManager->getShaderFromCode(s_instanceShader, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    m_sceneConstants = utils::getConstantBuffer(deviceManager, sizeof(AutomapConstants));

    std::array<nvrhi::VertexAttributeDesc, 2> attributes = {
        nvrhi::VertexAttributeDesc()
            .setName("POSITION")
            .setFormat(nvrhi::Format::RG32_FLOAT)
            .setOffset(offsetof(LineVertex, m_position))
            .setElementStride(sizeof(LineVertex)),
        nvrhi::VertexAttributeDesc()
            .setName("COLOR")
            .setFormat(nvrhi::Format::RGB32_FLOAT)
            .setOffset(offsetof(LineVertex, m_color))
            .setElementStride(sizeof(LineVertex)),
    };

    nvrhi::BindingLayoutDesc layoutDesc;
    layoutDesc.setVisibility(nvrhi::ShaderType::All)
        .addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
        .addItem(nvrhi::BindingLayoutItem::PushConstants(1, sizeof(AutomapPushConstants)));
    auto layout = deviceManager->getDevice()->createBindingLayout(layoutDesc);

    nvrhi::BindingSetDesc setDesc;
    setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()))
        .addItem(nvrhi::BindingSetItem::PushConstants(1, sizeof(AutomapPushConstants)));
    m_set = deviceManager->getDevice()->createBindingSet(setDesc, layout);

    nvrhi::InputLayoutHandle inputLayout =
        deviceManager->getDevice()->createInputLayout(attributes.data(), uint32_t(attributes.size()));

    {
        nvrhi::GraphicsPipelineDesc desc;
        desc.setPrimType(nvrhi::PrimitiveType::LineList);
        desc.renderState.depthStencilState.disableDepthWrite();
        desc.renderState.depthStencilState.disableDepthTest();
        desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
        desc.addBindingLayout(layout);
        desc.setInputLayout(inputLayout).setVertexShader(vs->getHandle()).setPixelShader(ps->getHandle());

        m_gPipeline = deviceManager->getDevice()->createGraphicsPipeline(
            desc, App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo());
    }

    {
        nvrhi::InputLayoutHandle inputLayout = deviceManager->getDevice()->createInputLayout(
            ::Vertex::attributes.data(), uint32_t(::Vertex::attributes.size()));

        nvrhi::GraphicsPipelineDesc desc;
        desc.setPrimType(nvrhi::PrimitiveType::TriangleList);
        desc.renderState.depthStencilState.disableDepthWrite();
        desc.renderState.depthStencilState.disableDepthTest();
        desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
        desc.setInputLayout(inputLayout).setVertexShader(cvs->getHandle()).setPixelShader(cps->getHandle());

        m_clearPipeline = deviceManager->getDevice()->createGraphicsPipeline(
            desc, App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo());
    }

    nvrhi::BindingLayoutDesc instanceLayoutDesc;
    instanceLayoutDesc.setVisibility(nvrhi::ShaderType::All)
        .addItem(nvrhi::BindingLayoutItem::ConstantBuffer(0))
        .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(0));
    m_instanceLayout = deviceManager->getDevice()->createBindingLayout(instanceLayoutDesc);

    {
        nvrhi::GraphicsPipelineDesc desc;
        desc.setPrimType(nvrhi::PrimitiveType::LineList);
        desc.renderState.depthStencilState.disableDepthWrite();
        desc.renderState.depthStencilState.disableDepthTest();
        desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
        desc.addBindingLayout(m_instanceLayout);
        desc.setInputLayout(inputLayout).setVertexShader(ivs->getHandle()).setPixelShader(ips->getHandle());

        m_iPipeline = deviceManager->getDevice()->createGraphicsPipeline(
            desc, App::get()->getRenderer()->getFramebuffer()->getFramebufferInfo());
    }

    m_playerMesh.addVertex(LineVertex{{-16.f, 0.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{18.f, 0.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{18.f, 0.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{9.f, 4.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{18.f, 0.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{9.f, -4.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{-16.f, 0.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{-20.f, 4.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{-16.f, 0.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{-20.f, -4.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{-12.f, 0.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{-16.f, 4.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{-12.f, 0.f}, {0, 1, 0}});
    m_playerMesh.addVertex(LineVertex{{-16.f, -4.f}, {0, 1, 0}});
    m_playerMesh.build(true);

    m_dotMesh.addVertex(LineVertex{{-2, 0}});
    m_dotMesh.addVertex(LineVertex{{2, 0}});
    m_dotMesh.addVertex(LineVertex{{0, -2}});
    m_dotMesh.addVertex(LineVertex{{0, 2}});
    m_dotMesh.build(true);

    m_thingMesh.addVertex(LineVertex{{-1.f, -1.f}});
    m_thingMesh.addVertex(LineVertex{{1.f, -1.f}});
    m_thingMesh.addVertex(LineVertex{{1.f, -1.f}});
    m_thingMesh.addVertex(LineVertex{{0.f, 1.f}});
    m_thingMesh.addVertex(LineVertex{{0.f, 1.f}});
    m_thingMesh.addVertex(LineVertex{{-1.f, -1.f}});
    m_thingMesh.build(true);

    m_timer = TIMER;
}

Automap::~Automap() {
    if (m_future.valid()) m_future.wait();
}

glm::mat4 makeAutomapViewProjection(
    glm::vec2 cameraPos, float cameraAngle, float zoom, float viewportWidth, float viewportHeight) {
    float halfWidth = viewportWidth / (2.f * zoom);
    float halfHeight = viewportHeight / (2.f * zoom);

    glm::mat4 projection = glm::ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, -1.0f, 1.0f);

    glm::mat4 view = glm::rotate(glm::mat4(1.f), glm::radians(cameraAngle), glm::vec3(0, 0, 1)) *
        glm::translate(glm::mat4(1.f), glm::vec3(-cameraPos, 0.f));

    return projection * view;
}

void Automap::draw(const FrameContext& ctx) {
    if (m_rebuild) {
        rebuild();
        m_rebuild = false;
    }

    Renderer* r = App::get()->getRenderer();
    auto fbi = r->getFramebuffer()->getFramebufferInfo();
    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();
    AutomapConstants con;

    con.m_viewProjection = makeAutomapViewProjection(
        m_offset,
        settings::get("automap.rotate", false) ? 90.f - m_game->m_viewAngle.toFixed().toFloat() : 0.f,
        m_zoom,
        fbi.width,
        fbi.height);
    m_sceneConstants.write(cmd, &con);

    clearScreen();
    drawLinedefs();
    drawPlayer();
    if (m_game->m_cheatsManager.getIDDTState() == IDDTState::All) {
        drawMobjs();
    }

    if (!settings::get("automap.follow", false)) {
        glm::mat4 projection = glm::ortho(-static_cast<float>(fbi.width),
                                          static_cast<float>(fbi.width),
                                          -static_cast<float>(fbi.height),
                                          static_cast<float>(fbi.height),
                                          -1.0f,
                                          1.0f);
        con.m_viewProjection = projection * glm::mat4(1.f);
        m_sceneConstants.write(cmd, &con);
        drawDot();
    }

    if (settings::get("hud.automap.show_name", true)) {
        std::string mapName;
        m_game->m_mapInfoManager.mapName(mapName);
        utils::drawString(m_guiRenderer, 0, 160, PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_LEFT), mapName);
    }

    if (settings::get("hud.automap.show_coordinates", false)) {
        auto& p = m_game->m_players[m_game->m_displayPlayer];
        if (m_game->m_playerInfo[m_game->m_displayPlayer].m_inGame && p.mo) {
            std::string coord = std::format("X: {:.1f}", m_game->m_players[m_game->m_displayPlayer].mo->x.toDouble());
            utils::drawString(m_guiRenderer,
                              305 - Font::getHudFont().getStringWidth(coord),
                              10,
                              PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_RIGHT_TOP),
                              coord);
            coord = std::format("Y: {:.1f}", m_game->m_players[m_game->m_displayPlayer].mo->y.toDouble());
            utils::drawString(m_guiRenderer,
                              305 - Font::getHudFont().getStringWidth(coord),
                              20,
                              PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_RIGHT_TOP),
                              coord);
            coord = std::format("Z: {:.1f}", m_game->m_players[m_game->m_displayPlayer].mo->z.toDouble());
            utils::drawString(m_guiRenderer,
                              305 - Font::getHudFont().getStringWidth(coord),
                              30,
                              PatchTranslation(VPT_TRANS | VPT_STRETCH | VPT_ALIGN_RIGHT_TOP),
                              coord);
        }
    }
}

void Automap::drawLinedefs() {
    if (m_vertices.empty()) return;

    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();
    Renderer* r = App::get()->getRenderer();
    auto fb = r->getFramebuffer();

    nvrhi::GraphicsState state;
    state.pipeline = m_gPipeline;
    state.viewport.addViewport(fb->getFramebufferInfo().getViewport());
    state.viewport.addScissorRect({0, (int)fb->getFramebufferInfo().width, 0, r->getViewHeight()});
    state.framebuffer = fb;
    state.addBindingSet(m_set);
    state.vertexBuffers = {{m_vtxBuffer, 0, 0}};
    cmd->setGraphicsState(state);

    AutomapPushConstants pc{glm::mat4x4{1.f}};
    cmd->setPushConstants(&pc, sizeof(AutomapPushConstants));

    nvrhi::DrawArguments args;
    args.setVertexCount(m_vertices.size());
    cmd->draw(args);
}

void Automap::drawMobjs() {
    auto deviceManager = App::get()->getDeviceManager();

    size_t i = 0;
    for (auto& thinker : m_game->m_playManager.m_thinkers[th_all]) {
        if (Mobj* mobj = dyn_cast<Mobj>(thinker.get())) {
            if (m_instanceData.size() <= i) {
                size_t size = i + 1;
                if (size < 100) size = 100;
                m_instanceData.resize(size * 2);
                m_instanceBuffer =
                    utils::getStructuredBuffer<AutomapInstanceData>(deviceManager, m_instanceData.size());

                nvrhi::BindingSetDesc setDesc;
                setDesc.addItem(nvrhi::BindingSetItem::ConstantBuffer(0, m_sceneConstants.getHandle()))
                    .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(0, m_instanceBuffer.getHandle()));
                m_instanceSet = deviceManager->getDevice()->createBindingSet(setDesc, m_instanceLayout);
            }

            auto& data = m_instanceData[i];

            bool isPlayer = mobj->player && mobj->player->mo == mobj;

            data.m_angle = -glm::radians(90.f - mobj->angle.toFixed().toFloat());
            data.m_radius = mobj->radius.toFloat();
            data.m_x = mobj->x.toFloat();
            data.m_y = mobj->y.toFloat();

            data.m_overrideColor = {0.65f, 0.65f, 0.65f, 1.f};

            if (isPlayer) {
                data.m_overrideColor = {0.2f, 1.0f, 0.2f, 0.f};
            } else if (mobj->flags & MF_MISSILE) {
                data.m_overrideColor = {1.0f, 0.2f, 0.8f, 1.f};
            } else if (mobj->flags & MF_COUNTKILL) {
                data.m_overrideColor = {1.0f, 0.15f, 0.1f, 1.f};
            } else if (mobj->flags & MF_SPECIAL) {
                data.m_overrideColor = {1.0f, 0.85f, 0.1f, 1.f};
            } else if (mobj->flags & MF_CORPSE) {
                data.m_overrideColor = {0.35f, 0.35f, 0.35f, 1.f};
            } else if (mobj->flags & MF_SOLID) {
                data.m_overrideColor = {0.2f, 0.65f, 1.0f, 1.f};
            }
            i++;
        }
    }

    nvrhi::ICommandList* cmd = deviceManager->getCommandList();
    Renderer* r = App::get()->getRenderer();
    auto fb = r->getFramebuffer();
    m_instanceBuffer.write(cmd, m_instanceData.data(), sizeof(AutomapInstanceData) * i);

    nvrhi::GraphicsState state;
    state.pipeline = m_iPipeline;
    state.viewport.addViewport(fb->getFramebufferInfo().getViewport());
    state.viewport.addScissorRect({0, (int)fb->getFramebufferInfo().width, 0, r->getViewHeight()});
    state.framebuffer = fb;
    state.addBindingSet(m_instanceSet);
    state.vertexBuffers = {{m_thingMesh.getVertexBuffer(), 0, 0}};
    cmd->setGraphicsState(state);

    nvrhi::DrawArguments args;
    args.setVertexCount(m_thingMesh.getVertices().size());
    args.setInstanceCount(i);
    cmd->draw(args);
}

void Automap::drawPlayer() {
    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();
    Renderer* r = App::get()->getRenderer();
    auto fb = r->getFramebuffer();

    nvrhi::GraphicsState state;
    state.pipeline = m_gPipeline;
    state.viewport.addViewport(fb->getFramebufferInfo().getViewport());
    state.viewport.addScissorRect({0, (int)fb->getFramebufferInfo().width, 0, r->getViewHeight()});
    state.framebuffer = fb;
    state.addBindingSet(m_set);
    state.vertexBuffers = {{m_playerMesh.getVertexBuffer(), 0, 0}};
    cmd->setGraphicsState(state);

    glm::mat4 model =
        glm::translate(glm::mat4(1.f), glm::vec3(m_game->m_viewX.toFloat(), m_game->m_viewY.toFloat(), 0.f)) *
        glm::rotate(glm::mat4(1.f), glm::radians(m_game->m_viewAngle.toFixed().toFloat()), glm::vec3(0, 0, 1));

    AutomapPushConstants pc{model};
    cmd->setPushConstants(&pc, sizeof(AutomapPushConstants));

    nvrhi::DrawArguments args;
    args.setVertexCount(m_playerMesh.getVertices().size());
    cmd->draw(args);
}

void Automap::drawDot() {
    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();
    Renderer* r = App::get()->getRenderer();
    auto fb = r->getFramebuffer();

    nvrhi::GraphicsState state;
    state.pipeline = m_gPipeline;
    state.viewport.addViewport(fb->getFramebufferInfo().getViewport());
    state.viewport.addScissorRect({0, (int)fb->getFramebufferInfo().width, 0, r->getViewHeight()});
    state.framebuffer = fb;
    state.addBindingSet(m_set);
    state.vertexBuffers = {{m_dotMesh.getVertexBuffer(), 0, 0}};
    cmd->setGraphicsState(state);

    AutomapPushConstants pc{glm::mat4{1.f}};
    cmd->setPushConstants(&pc, sizeof(AutomapPushConstants));

    nvrhi::DrawArguments args;
    args.setVertexCount(m_dotMesh.getVertices().size());
    cmd->draw(args);
}

void Automap::clearScreen() {
    Renderer* r = App::get()->getRenderer();
    auto fb = r->getFramebuffer();

    nvrhi::GraphicsState state;
    state.pipeline = m_clearPipeline;
    state.viewport.addViewport(fb->getFramebufferInfo().getViewport());
    state.viewport.addScissorRect({0, (int)fb->getFramebufferInfo().width, 0, r->getViewHeight()});
    state.framebuffer = fb;
    r->drawFullScreenQuad(state);
}

void Automap::rebuild() {
    m_vertices.clear();

    for (auto& ll : m_game->m_map.m_linedefs) {
        AutomapStyle style = styleForLine(ll);
        if (style == ams_invisible) continue;
        glm::vec3 color = colorForStyle(style);
        m_vertices.emplace_back(glm::vec2{ll.v1->m_x.toFloat(), ll.v1->m_y.toFloat()}, color);
        m_vertices.emplace_back(glm::vec2{ll.v2->m_x.toFloat(), ll.v2->m_y.toFloat()}, color);
    }

    reallocateBuffer(
        m_vtxBuffer, m_vertices.size() * sizeof(LineVertex), (m_vertices.size() + 5000) * sizeof(LineVertex), false);

    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();
    cmd->writeBuffer(m_vtxBuffer, m_vertices.data(), m_vertices.size() * sizeof(LineVertex));
}

void Automap::reallocateBuffer(nvrhi::BufferHandle& buffer,
                               size_t requiredSize,
                               size_t reallocateSize,
                               const bool indexBuffer) {
    if (buffer == nullptr || size_t(buffer->getDesc().byteSize) < requiredSize) {
        nvrhi::BufferDesc desc;
        desc.byteSize = uint32_t(reallocateSize);
        desc.structStride = 0;
        desc.debugName = indexBuffer ? "ImGui index buffer" : "ImGui vertex buffer";
        desc.canHaveUAVs = false;
        desc.isVertexBuffer = !indexBuffer;
        desc.isIndexBuffer = indexBuffer;
        desc.isDrawIndirectArgs = false;
        desc.isVolatile = false;
        desc.initialState = indexBuffer ? nvrhi::ResourceStates::IndexBuffer : nvrhi::ResourceStates::VertexBuffer;
        desc.keepInitialState = true;

        buffer = App::get()->getDeviceManager()->getDevice()->createBuffer(desc);

        if (!buffer) {
            throw std::runtime_error("Failed to create buffer");
        }
    }
}

void Automap::update(const FrameContext& ctx) {
    auto& input = ctx.input;

    m_timer -= ctx.dt;
    if (m_timer <= 0) {
        m_timer = TIMER;
        startDiscovery();
    }

    if (m_game->m_automapActive) {
        constexpr float zoomScrollFactor = 1.07f;
        constexpr float zoomFactor = 1.03f;

        if (input.getScrollDelta().y > 0)
            m_zoom *= zoomScrollFactor;
        else if (input.getScrollDelta().y < 0)
            m_zoom /= zoomScrollFactor;

        float z =
            utils::isKeybindHeld(Keybind::AutomapZoomIn, input) - utils::isKeybindHeld(Keybind::AutomapZoomOut, input);
        if (z != 0) m_zoom *= std::pow(zoomFactor, z * ctx.dt * 60.0f);

        if (utils::isKeybindPressed(Keybind::AutomapFollow, input)) {
            settings::set("automap.follow", !settings::get("automap.follow", false));
        }

        if (utils::isKeybindPressed(Keybind::AutomapRotate, input)) {
            settings::set("automap.rotate", !settings::get("automap.rotate", false));
        }
    }

    if (!settings::get("automap.follow", false) && m_offset != INVALID_OFFSET) {
        if (m_game->m_automapActive) {
            float h =
                utils::isKeybindHeld(Keybind::AutomapRight, input) - utils::isKeybindHeld(Keybind::AutomapLeft, input);
            float v = utils::isKeybindHeld(Keybind::AutomapForward, input) -
                utils::isKeybindHeld(Keybind::AutomapBackward, input);

            float speed = 700.f / m_zoom;

            m_offset += glm::vec2{h, v} * speed * ctx.dt;
        }
    } else {
        m_offset = glm::vec2{m_game->m_viewX.toFloat(), m_game->m_viewY.toFloat()};
    }

    auto ciddt = m_game->m_cheatsManager.getIDDTState();
    bool ccm = m_game->m_players[m_game->m_displayPlayer].powers[pw_allmap];
    if (m_prevIDDTState != ciddt || m_prevComputerMap != ccm) {
        m_rebuild = true;
    }
    m_prevIDDTState = ciddt;
    m_prevComputerMap = ccm;
}

void Automap::startDiscovery() {
    auto& player = m_game->m_players[m_game->m_displayPlayer];
    if (!player.mo) return;

    if (m_future.valid()) m_future.wait();

    for (Linedef* ll : m_discoveredFrame) {
        ll->flags |= ML_MAPPED;
        m_rebuild = true;
    }

    m_discoveredFrame.clear();

    m_future = utils::getThreadPool().submit_task([&]() { discover(player.mo->x, player.mo->y, player.mo->angle); });
}

class Clipper {
public:
    void add(glm::vec2 range) {
        range.x = glm::clamp(range.x, 0.0f, 1.0f);
        range.y = glm::clamp(range.y, 0.0f, 1.0f);

        if (range.x > range.y) std::swap(range.x, range.y);

        std::vector<glm::vec2> result;
        result.reserve(m_ranges.size() + 1);

        bool inserted = false;

        for (const auto& existing : m_ranges) {
            if (existing.y < range.x) {
                result.push_back(existing);
                continue;
            }

            if (range.y < existing.x) {
                if (!inserted) {
                    result.push_back(range);
                    inserted = true;
                }

                result.push_back(existing);
                continue;
            }

            range.x = std::min(range.x, existing.x);
            range.y = std::max(range.y, existing.y);
        }

        if (!inserted) result.push_back(range);

        m_ranges = std::move(result);
    }

    bool isFullyInside(glm::vec2 range) {
        for (glm::vec2 r : m_ranges) {
            if (range.x >= r.x && range.y <= r.y) return true;
        }
        return false;
    }

    const std::vector<glm::vec2>& ranges() const { return m_ranges; }

private:
    std::vector<glm::vec2> m_ranges;
};

void Automap::discover(Fixed x, Fixed y, Angle angle) {
    Clipper clipper;
    traverseBSP(m_game->m_map.m_nodes.empty() ? NF_SUBSECTOR : m_game->m_map.m_nodes.size() - 1, x, y, angle, clipper);
}

static bool rayIntersectsBBox(float ox, float oy, float dx, float dy, float minX, float minY, float maxX, float maxY) {
    float tmin = 0.0f;
    float tmax = std::numeric_limits<float>::infinity();

    if (std::abs(dx) < 1e-6f) {
        if (ox < minX || ox > maxX) return false;
    } else {
        float tx1 = (minX - ox) / dx;
        float tx2 = (maxX - ox) / dx;

        if (tx1 > tx2) std::swap(tx1, tx2);

        tmin = std::max(tmin, tx1);
        tmax = std::min(tmax, tx2);

        if (tmin > tmax) return false;
    }

    if (std::abs(dy) < 1e-6f) {
        if (oy < minY || oy > maxY) return false;
    } else {
        float ty1 = (minY - oy) / dy;
        float ty2 = (maxY - oy) / dy;

        if (ty1 > ty2) std::swap(ty1, ty2);

        tmin = std::max(tmin, ty1);
        tmax = std::min(tmax, ty2);

        if (tmin > tmax) return false;
    }

    return tmax >= 0.0f;
}

bool checkBBox(const std::array<Fixed, 4>& bbox, Fixed x, Fixed y, Angle angle, float fov) {
    const float px = x.toFloat();
    const float py = y.toFloat();

    const float minX = bbox[BOXLEFT].toFloat();
    const float maxX = bbox[BOXRIGHT].toFloat();
    const float minY = bbox[BOXBOTTOM].toFloat();
    const float maxY = bbox[BOXTOP].toFloat();

    if (px >= minX && px <= maxX && py >= minY && py <= maxY) {
        return true;
    }

    float a = glm::radians(angle.toFixed().toFloat());
    float halfFovRad = glm::radians(fov * 0.5f);

    float forwardX = std::cos(a);
    float forwardY = std::sin(a);

    float leftAngle = a + halfFovRad;
    float rightAngle = a - halfFovRad;

    float leftX = std::cos(leftAngle);
    float leftY = std::sin(leftAngle);

    float rightX = std::cos(rightAngle);
    float rightY = std::sin(rightAngle);

    if (rayIntersectsBBox(px, py, forwardX, forwardY, minX, minY, maxX, maxY)) return true;
    if (rayIntersectsBBox(px, py, leftX, leftY, minX, minY, maxX, maxY)) return true;
    if (rayIntersectsBBox(px, py, rightX, rightY, minX, minY, maxX, maxY)) return true;

    const float corners[4][2] = {
        {minX, minY},
        {minX, maxY},
        {maxX, minY},
        {maxX, maxY},
    };

    for (auto& corner : corners) {
        const float dx = corner[0] - px;
        const float dy = corner[1] - py;

        const float cornerAngle = std::atan2(dy, dx);

        float delta = cornerAngle - a;

        while (delta > M_PI) delta -= 2.0f * M_PI;
        while (delta < -M_PI) delta += 2.0f * M_PI;
        if (std::abs(delta) <= halfFovRad) return true;
    }

    return false;
}

void Automap::traverseBSP(int nodenum, Fixed x, Fixed y, Angle angle, Clipper& clipper) {
    constexpr float FOV = 110.f;

    if (nodenum & NF_SUBSECTOR) {
        processSubsector(nodenum & ~NF_SUBSECTOR, x, y, angle, FOV, clipper);
        return;
    }

    auto& map = m_game->m_map;
    auto& node = map.m_nodes[nodenum];
    int side = m_game->m_mapFormat->pointOnSide(x, y, map.m_nodes.at(nodenum));

    traverseBSP(node.children[side], x, y, angle, clipper);
    if (checkBBox(node.bbox[side ^ 1], x, y, angle, FOV)) {
        traverseBSP(node.children[side ^ 1], x, y, angle, clipper);
    }
}

class AngleInterval {
public:
    AngleInterval(double start, double end)
        : m_start(start)
        , m_end(end) {}
    AngleInterval(glm::vec2 interval)
        : m_start(interval.x)
        , m_end(interval.y) {}

    void shrinkToFit(const AngleInterval into) {
        if (!into.contains(m_start)) m_start = into.m_start;
        if (!into.contains(m_end)) m_end = into.m_end;
    }

    float start() const { return m_start; }
    float end() const { return m_end; }

    bool crossesOver0() const { return m_start > m_end; }

    bool contains(float angle) const {
        if (crossesOver0()) {
            return angle >= m_start || angle <= m_end;
        }
        return angle >= m_start && angle <= m_end;
    }

    bool isFullyOut(const AngleInterval from) const {
        if (crossesOver0() && from.crossesOver0()) {
            // both contain 0 rad, so they MUST overlap at 0
            return false;
        }

        if (crossesOver0()) {
            AngleInterval part1{m_start, glm::two_pi<double>()};
            AngleInterval part2{0.0f, m_end};
            return part1.isFullyOut(from) && part2.isFullyOut(from);
        }

        if (from.crossesOver0()) {
            AngleInterval part1{from.m_start, glm::two_pi<double>()};
            AngleInterval part2{0.0f, from.m_end};
            return isFullyOut(part1) && isFullyOut(part2);
        }

        return m_end < from.m_start || m_start > from.m_end;
    }

    bool isPartiallyIn(const AngleInterval who) const { return !isFullyOut(who); }

    float angleLiesIn(double angle) const {
        if (m_start == m_end) return 0.f;
        return (angle - m_start) / (m_end - m_start);
    }

    glm::vec2 intervalLiesIn(const AngleInterval interval) {
        return {angleLiesIn(interval.m_start), angleLiesIn(interval.m_end)};
    }

private:
    double m_start;
    double m_end;
};

AngleInterval getInterval(Linedef* ll, glm::dvec2 point) {
    glm::dvec2 v1{ll->v1->m_x.toDouble(), ll->v1->m_y.toDouble()};
    glm::dvec2 v2{ll->v2->m_x.toDouble(), ll->v2->m_y.toDouble()};

    double a1 = glm::wrapAngle(std::atan2(double(v1.y) - double(point.y), double(v1.x) - double(point.x)));
    double a2 = glm::wrapAngle(std::atan2(double(v2.y) - double(point.y), double(v2.x) - double(point.x)));

    double cw = std::fmod(a2 - a1 + glm::tau<double>(), glm::tau<double>());
    double ccw = glm::two_pi<double>() - cw;

    return cw < ccw ? AngleInterval{a1, a2} : AngleInterval{a2, a1};
}

bool Automap::isOccluder(const Linedef& ll) {
    if (!ll.backsector) return true;
    if (!ll.frontsector) return true;

    Sector* front =
        ll.frontsector->heightsec != -1 ? &m_game->m_map.m_sectors[ll.frontsector->heightsec] : ll.frontsector;
    Sector* back = ll.backsector->heightsec != -1 ? &m_game->m_map.m_sectors[ll.backsector->heightsec] : ll.backsector;

    return front->floorheight >= back->ceilingheight || back->floorheight >= front->ceilingheight ||
        front->ceilingheight <= back->floorheight || back->ceilingheight <= front->floorheight;
}

void Automap::processSubsector(int ssi, Fixed x, Fixed y, Angle a, float fov, Clipper& clipper) {
    auto& ss = m_game->m_map.m_subsectors[ssi];

    double ang = a.toFixed().toDouble();
    double rad = glm::radians(ang);
    AngleInterval cameraInterval = {rad - glm::radians(fov * 0.5), rad + glm::radians(fov * 0.5)};

    for (int i = 0; i < ss.numlines; i++) {
        const Seg& seg = m_game->m_map.m_segs[ss.firstline + i];
        if (!seg.linedef) continue;

        AngleInterval interval = getInterval(seg.linedef, {x.toDouble(), y.toDouble()});
        if (interval.isFullyOut(cameraInterval)) continue;

        interval.shrinkToFit(cameraInterval);
        glm::vec2 range = cameraInterval.intervalLiesIn(interval);
        if (clipper.isFullyInside(range)) continue;
        if (isOccluder(*seg.linedef)) clipper.add(range);

        if (seg.linedef->flags & ML_MAPPED || seg.linedef->flags & ML_DONTDRAW) continue;

        m_discoveredFrame.push_back(seg.linedef);
    }
}

//
// Determines visible lines, draws them.
// This is LineDef based, not LineSeg based.
//
// jff 1/5/98 many changes in this routine
// backward compatibility not needed, so just changes, no ifs
// addition of clauses for:
//    doors opening, keyed door id, secret sectors,
//    teleports, exit lines, key things
// ability to suppress any of added features or lines with no height changes
//
// support for gamma correction in automap abandoned
//
// jff 4/3/98 changed mapcolor_xxxx=0 as control to disable feature
// jff 4/3/98 changed mapcolor_xxxx=-1 to disable drawing line completely
//

AutomapStyle Automap::styleForLine(const doom::Linedef& ll) {
    switch (ll.automap_style) {
    case ams_default:
        break;

    case ams_extra_floor:
    case ams_portal:
    case ams_special:
        if (!ll.backsector) return ams_one_sided;
        return ams_two_sided;

    default:
        return ll.automap_style;
    }

    auto iddt = m_game->m_cheatsManager.getIDDTState();
    bool revealAutomap = iddt > IDDTState::Disabled;
    bool drawHiddenSecrets = false;
    bool drawRevealedSecrets = false;

    auto& mf = m_game->m_mapFormat;

    if (revealAutomap || (ll.flags & ML_MAPPED)) {
        if ((ll.flags & ML_DONTDRAW) && !revealAutomap) return ams_invisible;

        if (!(ll.flags & ML_SECRET) && mf->doorType(ll) != doom::MapFormat::door_type_none) return ams_locked;

        if ((mf->isSecretExitLine(ll) && !mf->isExitLine(ll))) return ams_exit_secret;

        if ((mf->isExitLine(ll) || mf->isSecretExitLine(ll))) return ams_exit;

        if ((mf->isDeathSecretExitLine(ll) && !mf->isDeathExitLine(ll))) return ams_exit_secret;

        if ((mf->isDeathExitLine(ll) || mf->isDeathSecretExitLine(ll))) return ams_exit;

        if (!ll.backsector) // 1-sided
        {
            if (drawHiddenSecrets && ll.frontsector->isSecret())
                return ams_secret;
            else if (drawRevealedSecrets && ll.frontsector->isRevealedSecret())
                return ams_revealed_secret;
            else
                return ams_one_sided;
        } else // 2-sided
        {
            if (!(ll.flags & ML_SECRET) && m_game->m_playManager.isTeleportLine(&ll)) {
                return ams_teleport;
            } else if (ll.flags & ML_SECRET) {
                return ams_one_sided;
            } else if (!(ll.flags & ML_SECRET) &&
                       ((ll.backsector->floorheight == ll.backsector->ceilingheight) ||
                        (ll.frontsector->floorheight == ll.frontsector->ceilingheight))) {
                return ams_closed_door;
            } else if (drawHiddenSecrets && (ll.frontsector->isSecret() || ll.backsector->isSecret())) {
                return ams_secret;
            } else if (drawRevealedSecrets &&
                       (ll.frontsector->isRevealedSecret() || ll.backsector->isRevealedSecret())) {
                return ams_revealed_secret;
            } else if ((m_game->m_playManager.isDeathExit(ll.frontsector) ||
                        m_game->m_playManager.isDeathExit(ll.backsector))) {
                return ams_exit_secret;
            } else if ((m_game->m_playManager.isDeathExit(ll.frontsector) ||
                        m_game->m_playManager.isDeathExit(ll.backsector))) {
                return ams_exit;
            } else if (ll.backsector->floorheight != ll.frontsector->floorheight) {
                return ams_floor_diff;
            } else if (ll.backsector->ceilingheight != ll.frontsector->ceilingheight) {
                return ams_ceiling_diff;
            } else if (revealAutomap) {
                return ams_two_sided;
            }
        }
    } else if (m_game->m_players[m_game->m_displayPlayer].powers[pw_allmap] || (ll.flags & ML_REVEALED)) {
        if (!(ll.flags & ML_DONTDRAW)) {
            // if (mapcolor_p->flat || !ll.backsector ||
            //     ll.backsector->floorheight != ll.frontsector->floorheight ||
            //     ll.backsector->ceilingheight != ll.frontsector->ceilingheight)
            return ams_unseen;
        }
    }

    return ams_invisible;
}

glm::vec3 Automap::colorForStyle(doom::AutomapStyle style) {
    WadManager* wm = WadManager::get();

    switch (style) {
    case ams_one_sided:
        return wm->getPaletteColor(23);
    case ams_two_sided:
        return wm->getPaletteColor(88);
    case ams_floor_diff:
        return wm->getPaletteColor(55);
    case ams_ceiling_diff:
        return wm->getPaletteColor(215);
    case ams_closed_door:
        return wm->getPaletteColor(208);
    case ams_locked:
        return wm->getPaletteColor(175);
    case ams_teleport:
        return wm->getPaletteColor(119);
    case ams_secret:
        return wm->getPaletteColor(252);
    case ams_revealed_secret:
        return wm->getPaletteColor(112);
    case ams_exit:
    case ams_exit_secret:
        return wm->getPaletteColor(23);
    case ams_unseen:
    case ams_unseen_secret:
        return wm->getPaletteColor(104);
    default:
        return glm::vec3(0.0f);
    }
}