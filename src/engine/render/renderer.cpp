#include "engine/render/renderer.hpp"
#include "imgui.h"
#include "nvrhi/nvrhi.h"

Renderer::Renderer(DeviceManager* deviceManager, AssetManager* assetManager) : m_deviceManager(deviceManager) {
	IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    m_imgui.init(deviceManager->getDevice(), assetManager);
	ImGuiIO& io = ImGui::GetIO();
	(void)io;
	io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
	ImGui::StyleColorsDark();
    if(std::filesystem::exists("robotomono-regular.ttf")) {
        ImFont* font = io.Fonts->AddFontFromFileTTF("robotomono-regular.ttf", 18.0f);
        io.Fonts->Build();
        io.FontDefault = font;
    }

    // m_commandList = deviceManager->getDevice()->createCommandList();
}

Renderer::~Renderer() {
    ImGui::DestroyContext();
}

void Renderer::beginFrame() {
    if(m_imguiFrameOpened) {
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

void Renderer::resizeInternal(glm::vec2 size) {
    for(auto& resize : m_onResizeCallbacks) resize(size);
    m_imgui.backbufferResizing();
}