#include "engine/render/renderer.hpp"
#include "app.hpp"
#include "engine/render/vertex.hpp"
#include "settings.hpp"
#include "stretch.hpp"
#include "utils.hpp"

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
    o_col = color;
}
)";

static std::string s_wipeShader = R"(
#define COLUMNS 320

void VSMain(
	float3 i_pos : POSITION,
    float2 i_uv : TEXCOORD0,
	out float4 o_pos : SV_Position,
	out float2 o_uv : TEXCOORD0
) {
    o_pos = float4(i_pos, 1);
    o_uv = i_uv;
}

Texture2D g_start : register(t0);
Texture2D g_end : register(t1);
SamplerState g_sampler : register(s0);

StructuredBuffer<float> g_colOffset : register(t2);

void PSMain(
    float4 pos : SV_Position,
    float2 uv : TEXCOORD0,
    out float4 o_col : SV_Target0
) {
    uint col = (uint)(uv.x * COLUMNS);
    float yoff = g_colOffset[col] / 200.f;
    if(yoff < 0) yoff = 0;
    float yPix = uv.y;

    if (yPix < yoff) {
        o_col = g_end.Sample(g_sampler, uv);
    } else {
        float2 suv = float2(uv.x, (yPix - yoff));
        o_col = g_start.Sample(g_sampler, suv);
    }
}
)";

Renderer::Renderer(DeviceManager* deviceManager, AssetManager* assetManager)
    : m_deviceManager(deviceManager) {
#ifdef AXDOOM_DEBUG
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    m_imgui.init(deviceManager->getDevice(), assetManager);
    ImGuiIO& io = ImGui::GetIO();
    (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImGui::StyleColorsDark();
    if (std::filesystem::exists("robotomono-regular.ttf")) {
        ImFont* font = io.Fonts->AddFontFromFileTTF("robotomono-regular.ttf", 18.0f);
        io.FontDefault = font;
    }
#endif

    auto resize = [this]() { m_gameplayResize = true; };
    m_subscriptions.push_back(settings::addCallback("display.resolution.width", resize));
    m_subscriptions.push_back(settings::addCallback("display.resolution.height", resize));
    m_subscriptions.push_back(settings::addCallback(
        "display.blocks", [this]() { changeViewHeight(settings::get<int>("display.blocks", 10) == 11); }));
    m_subscriptions.push_back(settings::addCallback("display.auto_resolution", [this]() {
        if (!settings::get("display.auto_resolution", true)) return;
        auto& fbi = getSwapchainFramebuffer()->getFramebufferInfo();
        settings::set("display.resolution.width", fbi.width);
        settings::set("display.resolution.height", fbi.height);
    }));
    m_subscriptions.push_back(settings::addCallback("display.aspect", resize));

    m_vs = assetManager->getShaderFromCode(s_shader, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    m_ps = assetManager->getShaderFromCode(s_shader, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);
    m_wipeVs = assetManager->getShaderFromCode(s_wipeShader, "VSMain", ShaderType::Vertex, ShaderLanguage::HLSL);
    m_wipePs = assetManager->getShaderFromCode(s_wipeShader, "PSMain", ShaderType::Pixel, ShaderLanguage::HLSL);

    m_columnBuffer = utils::getStructuredBuffer<float>(deviceManager, COLUMNS);

    {
        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.setVisibility(nvrhi::ShaderType::All)
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
            .addItem(nvrhi::BindingLayoutItem::Sampler(0));
        m_layout = deviceManager->getDevice()->createBindingLayout(layoutDesc);
    }

    {
        nvrhi::BindingLayoutDesc layoutDesc;
        layoutDesc.setVisibility(nvrhi::ShaderType::All)
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(0))
            .addItem(nvrhi::BindingLayoutItem::Texture_SRV(1))
            .addItem(nvrhi::BindingLayoutItem::StructuredBuffer_SRV(2))
            .addItem(nvrhi::BindingLayoutItem::Sampler(0));
        m_wipeLayout = deviceManager->getDevice()->createBindingLayout(layoutDesc);
    }

    gameplayResize(
        glm::ivec2(settings::get("display.resolution.width", 320), settings::get("display.resolution.height", 200)),
        deviceManager);

    nvrhi::FramebufferInfo fbInfo;
    fbInfo.sampleCount = 1;
    fbInfo.sampleQuality = 0;
    fbInfo.depthFormat = nvrhi::Format::D32;
    fbInfo.addColorFormat(nvrhi::Format::BGRA8_UNORM);

    {
        nvrhi::InputLayoutHandle inputLayout = deviceManager->getDevice()->createInputLayout(
            Vertex::attributes.data(), uint32_t(Vertex::attributes.size()), m_vs->getHandle());

        nvrhi::GraphicsPipelineDesc desc;
        desc.setPrimType(nvrhi::PrimitiveType::TriangleList);
        desc.renderState.depthStencilState.disableDepthWrite();
        desc.renderState.depthStencilState.disableDepthTest();
        desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
        desc.addBindingLayout(m_layout);
        desc.setInputLayout(inputLayout).setVertexShader(m_vs->getHandle()).setPixelShader(m_ps->getHandle());

        m_gPipeline = deviceManager->getDevice()->createGraphicsPipeline(desc, fbInfo);
    }

    {
        nvrhi::InputLayoutHandle inputLayout = deviceManager->getDevice()->createInputLayout(
            Vertex::attributes.data(), uint32_t(Vertex::attributes.size()), m_wipeVs->getHandle());

        nvrhi::GraphicsPipelineDesc desc;
        desc.setPrimType(nvrhi::PrimitiveType::TriangleList);
        desc.renderState.depthStencilState.disableDepthWrite();
        desc.renderState.depthStencilState.disableDepthTest();
        desc.renderState.rasterState.cullMode = nvrhi::RasterCullMode::Back;
        desc.addBindingLayout(m_wipeLayout);
        desc.setInputLayout(inputLayout).setVertexShader(m_wipeVs->getHandle()).setPixelShader(m_wipePs->getHandle());

        m_gWipePipeline = deviceManager->getDevice()->createGraphicsPipeline(desc, fbInfo);
    }
}

Renderer::~Renderer() {
#ifdef AXDOOM_DEBUG
    ImGui::DestroyContext();
#endif
}

bool Renderer::beginFrame() {
#ifdef AXDOOM_DEBUG
    if (m_imguiFrameOpened) {
        ImGui::EndFrame();
        m_imguiFrameOpened = false;
    }
    m_imgui.updateFontTexture();

    auto fb = getSwapchainFramebuffer();

    ImGuiIO& io = ImGui::GetIO();
    auto info = fb->getFramebufferInfo();
    io.DisplaySize = ImVec2(info.width, info.height);
    io.DisplayFramebufferScale = ImVec2(1.f, 1.f);
    io.MouseDrawCursor = false;

    ImGui::NewFrame();
    m_imguiFrameOpened = true;
#endif

    if (m_gameplayResize) {
        gameplayResize(
            glm::ivec2(settings::get("display.resolution.width", 320), settings::get("display.resolution.height", 200)),
            App::get()->getDeviceManager());
        m_gameplayResize = false;
    }

    return true;
}

static nvrhi::Viewport getGameplayViewport(uint32_t winW, uint32_t winH, uint32_t w, uint32_t h) {
    float winAspect = static_cast<float>(winW) / static_cast<float>(winH);
    float targetAspect = static_cast<float>(w) / static_cast<float>(h);

    switch (settings::get("display.aspect", 0)) {
    case 1:
        targetAspect = 16.0f / 9.0f;
        break;
    case 2:
        targetAspect = 16.0f / 10.0f;
        break;
    case 3:
        targetAspect = 4.0f / 3.0f;
        break;
    case 4:
        targetAspect = 5.0f / 4.0f;
        break;
    default:
        break;
    }

    float vpW = static_cast<float>(winW);
    float vpH = static_cast<float>(winH);

    if (winAspect > targetAspect) {
        vpW = vpH * targetAspect;
    } else {
        vpH = vpW / targetAspect;
    }

    float minX = (static_cast<float>(winW) - vpW) * 0.5f;
    float minY = (static_cast<float>(winH) - vpH) * 0.5f;

    return nvrhi::Viewport(minX, minX + vpW, minY, minY + vpH, 0.0f, 1.0f);
}

void Renderer::drawGameplayFramebuffer(const FrameContext& ctx) {
    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();
    nvrhi::IFramebuffer* fb = getSwapchainFramebuffer();
    const auto& fbi = fb->getFramebufferInfo();
    auto& gameplayFbi = getFramebuffer()->getFramebufferInfo();

    cmd->clearState();

    nvrhi::Viewport vp = getGameplayViewport(fbi.width, fbi.height, gameplayFbi.width, gameplayFbi.height);

    if (!m_wiping) {
        nvrhi::GraphicsState state;
        state.pipeline = m_gPipeline;
        state.bindings = {m_set};
        state.viewport.addViewportAndScissorRect(vp);
        state.framebuffer = fb;
        drawFullScreenQuad(state);
    } else {
        if (!m_copied) {
            cmd->copyTexture(m_wipeNew, {}, m_out, {});
            m_copied = true;
        }

        m_wiping = !doWipe(ctx.dt);
        m_columnBuffer.write(cmd, m_columns.data(), m_columns.size() * sizeof(float));

        cmd->clearState();
        nvrhi::GraphicsState state;
        state.pipeline = m_gWipePipeline;
        state.bindings = {m_wipeSet};
        state.viewport.addViewportAndScissorRect(vp);
        state.framebuffer = fb;
        drawFullScreenQuad(state);
    }
}

void Renderer::endFrame(const FrameContext& ctx) {
#ifdef AXDOOM_DEBUG
    ImGui::Render();
    m_imgui.render(ctx, getSwapchainFramebuffer());
    m_imguiFrameOpened = false;
#endif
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

void Renderer::resizeInternal(glm::ivec2 res) {
#ifdef AXDOOM_DEBUG
    m_imgui.backbufferResizing();
#endif

    if (settings::get("display.auto_resolution", true)) {
        settings::set("display.resolution.width", res.x);
        settings::set("display.resolution.height", res.y);
    }
}

void Renderer::changeViewHeight(bool fullheight) {
    auto& fbi = getFramebuffer()->getFramebufferInfo();
    if (fullheight) {
        m_viewHeight = fbi.height;
    } else {
        m_viewHeight = fbi.height - m_stretch.m_scaledHeight;
    }
}

void Renderer::gameplayResize(glm::ivec2 res, DeviceManager* dm) {
    createGameplayFramebuffer(res, dm);
    m_ratioMultiplier = res.x;
    m_ratioScale = res.y;
    reduceFraction(m_ratioMultiplier, m_ratioScale);

    if (res.y == 200 || res.y == 400) {
        m_ratioMultiplier = res.x * 5;
        m_ratioScale = res.y * 6;
        reduceFraction(m_ratioMultiplier, m_ratioScale);
    }

    {
        unsigned int new_multiplier = m_ratioMultiplier;
        unsigned int new_scale = m_ratioScale;
        int render_aspect = settings::get("display.aspect", 0);

        // Hardcoded to match render_aspects_list
        switch (render_aspect) {
        default:
            break;
        case 1:
            new_multiplier = 16;
            new_scale = 9;
            break;
        case 2:
            new_multiplier = 16;
            new_scale = 10;
            break;
        case 3:
            new_multiplier = 4;
            new_scale = 3;
            break;
        case 4:
            new_multiplier = 5;
            new_scale = 4;
            break;
        }

        if (m_ratioMultiplier != new_multiplier || m_ratioScale != new_scale) {
            m_ratioMultiplier = new_multiplier;
            m_ratioScale = new_scale;
        }
    }

    m_renderRatio = (1.6f / 1.333333f) * m_ratioMultiplier / m_ratioScale;
    std::swap(m_ratioMultiplier, m_ratioScale);
    m_ratioMultiplier *= 4;
    m_ratioScale *= 3;
    reduceFraction(m_ratioMultiplier, m_ratioScale);
    m_tallScreen = m_ratioScale < m_ratioMultiplier;

    constexpr int FRACBITS = 16;
    constexpr int FRACUNIT = (1 << FRACBITS);

    if (m_tallScreen) {
        float ratioQuotient = (float)m_ratioMultiplier / m_ratioScale;
        float ratioPercentage = (ratioQuotient - 1) * 100.0;
        m_pspriteOffset = (int)(ratioPercentage * FRACUNIT);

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

    m_stretch.evaluatePatchScale();
    m_stretch.setupParams();

    int blocks = settings::get<int>("display.blocks", 10);
    changeViewHeight(blocks == 11);
    m_viewWidth = res.x;
}

void Renderer::createGameplayFramebuffer(glm::ivec2 res, DeviceManager* dm) {
    auto device = dm->getDevice();

    nvrhi::TextureDesc texDesc;
    texDesc.setDimension(nvrhi::TextureDimension::Texture2D)
        .setWidth(res.x)
        .setHeight(res.y)
        .setSampleCount(1)
        .setIsRenderTarget(true)
        .enableAutomaticStateTracking(nvrhi::ResourceStates::RenderTarget);

    texDesc.setFormat(nvrhi::Format::RGBA8_UNORM);
    m_out = device->createTexture(texDesc);

    texDesc.setFormat(nvrhi::Format::D32);
    texDesc.enableAutomaticStateTracking(nvrhi::ResourceStates::DepthWrite);
    auto depth = device->createTexture(texDesc);

    nvrhi::FramebufferDesc fbDesc;
    fbDesc.addColorAttachment(m_out);
    fbDesc.setDepthAttachment(depth);
    m_gameplayFramebuffer = device->createFramebuffer(fbDesc);

    texDesc.setFormat(nvrhi::Format::RGBA8_UNORM)
        .setIsRenderTarget(false)
        .enableAutomaticStateTracking(nvrhi::ResourceStates::ShaderResource);
    m_wipeOld = device->createTexture(texDesc);
    m_wipeNew = device->createTexture(texDesc);

    auto sampler = device->createSampler(
        nvrhi::SamplerDesc().setAllAddressModes(nvrhi::SamplerAddressMode::Wrap).setAllFilters(false));

    {
        auto setDesc = nvrhi::BindingSetDesc()
                           .addItem(nvrhi::BindingSetItem::Sampler(0, sampler))
                           .addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_out));
        m_set = device->createBindingSet(setDesc, m_layout);
    }

    {
        auto setDesc = nvrhi::BindingSetDesc()
                           .addItem(nvrhi::BindingSetItem::Sampler(0, sampler))
                           .addItem(nvrhi::BindingSetItem::Texture_SRV(0, m_wipeOld))
                           .addItem(nvrhi::BindingSetItem::Texture_SRV(1, m_wipeNew))
                           .addItem(nvrhi::BindingSetItem::StructuredBuffer_SRV(2, m_columnBuffer.getHandle()));
        m_wipeSet = device->createBindingSet(setDesc, m_wipeLayout);
    }
}

void Renderer::drawFullScreenQuad(nvrhi::GraphicsState& state) {
    auto deviceManager = App::get()->getDeviceManager();
    nvrhi::ICommandList* cmd = deviceManager->getCommandList();

    if (!m_quadVertexBuffer) {
        std::array<Vertex, 4> vertices{Vertex{{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f}},
                                       {{1.0f, -1.0f, 0.0f}, {1.0f, 1.0f}},
                                       {{1.0f, 1.0f, 0.0f}, {1.0f, 0.0f}},
                                       {{-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f}}};
        std::array<uint32_t, 6> indices{2, 1, 0, 3, 2, 0};

        nvrhi::BufferDesc vertexBufferDesc;
        vertexBufferDesc.byteSize = vertices.size() * sizeof(Vertex);
        vertexBufferDesc.isVertexBuffer = true;
        vertexBufferDesc.debugName = "VertexBuffer";
        vertexBufferDesc.initialState = nvrhi::ResourceStates::CopyDest;
        m_quadVertexBuffer = deviceManager->getDevice()->createBuffer(vertexBufferDesc);

        cmd->beginTrackingBufferState(m_quadVertexBuffer, nvrhi::ResourceStates::CopyDest);
        cmd->writeBuffer(m_quadVertexBuffer, vertices.data(), vertices.size() * sizeof(Vertex));
        cmd->setPermanentBufferState(m_quadVertexBuffer, nvrhi::ResourceStates::VertexBuffer);

        nvrhi::BufferDesc indexBufferDesc;
        indexBufferDesc.byteSize = indices.size() * sizeof(uint32_t);
        indexBufferDesc.isIndexBuffer = true;
        indexBufferDesc.debugName = "IndexBuffer";
        indexBufferDesc.initialState = nvrhi::ResourceStates::CopyDest;
        m_quadIndexBuffer = deviceManager->getDevice()->createBuffer(indexBufferDesc);

        cmd->beginTrackingBufferState(m_quadIndexBuffer, nvrhi::ResourceStates::CopyDest);
        cmd->writeBuffer(m_quadIndexBuffer, indices.data(), indices.size() * sizeof(uint32_t));
        cmd->setPermanentBufferState(m_quadIndexBuffer, nvrhi::ResourceStates::IndexBuffer);
    }

    state.vertexBuffers = {{m_quadVertexBuffer, 0, 0}};
    state.indexBuffer = {m_quadIndexBuffer, nvrhi::Format::R32_UINT, 0};
    cmd->setGraphicsState(state);
    nvrhi::DrawArguments args;
    args.setVertexCount(6);
    cmd->drawIndexed(args);
}

void Renderer::startWipe() {
    m_wiping = true;
    m_copied = false;

    std::uniform_int_distribution<int> firstDist(0, 15);
    std::uniform_int_distribution<int> stepDist(-1, 1);

    m_columns[0] = -firstDist(m_rng);

    for (size_t i = 1; i < COLUMNS; i++) {
        int r = stepDist(m_rng);
        m_columns[i] = m_columns[i - 1] + r;

        if (m_columns[i] > 0) m_columns[i] = 0;
        if (m_columns[i] == -16) m_columns[i] = -15;
    }

    nvrhi::ICommandList* cmd = App::get()->getDeviceManager()->getCommandList();
    m_columnBuffer.write(cmd, m_columns.data(), m_columns.size() * sizeof(float));
    cmd->copyTexture(m_wipeOld, {}, m_out, {});
}

bool Renderer::doWipe(float dt) {
    static constexpr float TICRATE = 35.0f;

    dt = std::min(dt, 0.1f);

    bool done = true;
    for (size_t i = 0; i < COLUMNS; i++) {
        if (m_columns[i] < 0.0f) {
            m_columns[i] += TICRATE * dt;
            if (m_columns[i] > 0.0f) m_columns[i] = 0.0f;
            done = false;
        } else if (m_columns[i] < 200.0f) {
            float dy = (m_columns[i] < 16.0f) ? (m_columns[i] + 1.0f) : 8.0f;
            float vel = dy * TICRATE;
            m_columns[i] += vel * dt;
            if (m_columns[i] > 200.0f) m_columns[i] = 200.0f;
            done = false;
        }
    }
    return done;
}
