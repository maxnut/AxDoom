#include "engine/render/renderer.hpp"
#include "settings.hpp"
#include "stretch.hpp"

Renderer::Renderer(DeviceManager* deviceManager, AssetManager* assetManager)
    : m_deviceManager(deviceManager) {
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

    // m_commandList = deviceManager->getDevice()->createCommandList();
}

Renderer::~Renderer() {
    ImGui::DestroyContext();
}

void Renderer::beginFrame() {
    if (m_imguiFrameOpened) {
        ImGui::EndFrame();
        m_imguiFrameOpened = false;
    }

    m_imgui.updateFontTexture();

    auto fb = getFramebuffer();

    ImGuiIO& io = ImGui::GetIO();
    auto info = fb->getFramebufferInfo();
    io.DisplaySize = ImVec2(info.width, info.height);
    io.DisplayFramebufferScale = ImVec2(1.f, 1.f);
    io.MouseDrawCursor = false;

    ImGui::NewFrame();
    m_imguiFrameOpened = true;
}

void Renderer::endFrame() {
    ImGui::Render();
    m_imgui.render(getFramebuffer());
    m_imguiFrameOpened = false;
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

void Renderer::resizeInternal(glm::vec2 res) {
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

    for (auto& resize : m_onResizeCallbacks) resize(res);
    m_imgui.backbufferResizing();

    m_stretch.evaluatePatchScale();
    m_stretch.setupParams();

    auto changeViewHeight = [&, res]() {
        int blocks = settings::get<int>("display.blocks", 10);
        if (blocks == 11) {
            m_viewHeight = res.y;
        } else {
            m_viewHeight = res.y - m_stretch.m_scaledHeight;
        }
    };
    changeViewHeight();
    settings::addCallback("display.blocks", changeViewHeight);
    m_viewWidth = res.x;
}