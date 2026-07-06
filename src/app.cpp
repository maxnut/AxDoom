#include "app.hpp"
#include "engine/core/window.hpp"
#include "GLFW/glfw3.h"
#include "imgui.h"
#include "nvrhi/utils.h"
#include "spdlog/common.h"
#include "spdlog/spdlog.h"
#include "platform/vulkan/vk_app.hpp"
#include "utils.hpp"
#include <chrono>

using Clock = std::chrono::steady_clock;
using TimePoint = std::chrono::steady_clock::time_point;

std::unique_ptr<App> App::s_instance = nullptr;

App::App() {
    spdlog::set_pattern("[%^%l%$] %v");
    spdlog::set_level(spdlog::level::trace);
    glfwInit();
}

void App::setup(GraphicsAPI api) {
    switch (api) {
    case GraphicsAPI::Vulkan: {
        s_instance = std::make_unique<VulkanApp>();
        break;
    }
    default:
        throw std::runtime_error("Unsupported graphics API");
    }
}

void App::run() {
    m_settings.loadSettings(utils::getAppDirectory(utils::AppDirectory::Config) / "settings.json");
    m_settings.addCallback("display.fullscreen",
                           [&]() { m_window->setFullscreen(m_settings.get<bool>("display.fullscreen")); });
    m_window->setFullscreen(m_settings.get<bool>("display.fullscreen", false));
    getInput().init(m_window.get());
    m_lastFrameTime = Clock::now();
    TimePoint nextFrameTime = m_lastFrameTime;

    while (!m_window->shouldClose()) {
        const int targetFPS = m_targetFPS;

        if (targetFPS > 0) {
            const auto targetFrameTime = std::chrono::duration<double>(1.0 / static_cast<double>(targetFPS));

            nextFrameTime += std::chrono::duration_cast<Clock::duration>(targetFrameTime);
        }

        const TimePoint now = Clock::now();
        m_deltaTime = std::chrono::duration<double>(now - m_lastFrameTime).count();
        m_lastFrameTime = now;

        update();
        draw();

        if (targetFPS > 0) {
            while (true) {
                const TimePoint current = Clock::now();
                const auto remaining = nextFrameTime - current;

                if (remaining <= std::chrono::milliseconds(2)) break;

                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }

            while (Clock::now() < nextFrameTime) {
                std::this_thread::yield();
            }

            const TimePoint afterWait = Clock::now();

            if (afterWait > nextFrameTime + std::chrono::milliseconds(250)) {
                nextFrameTime = afterWait;
            }
        }
    }
    for (auto& l : m_currentLayers) l->onDestroy();
    m_settings.saveSettings(utils::getAppDirectory(utils::AppDirectory::Config) / "settings.json");
}

void App::update() {
    nvrhi::ICommandList* cmd = m_deviceManager->m_commandList;
    cmd->open();

    for (auto& pending : m_pendingRemoveLayers) {
        pending->onDestroy();
        m_currentLayers.erase(std::remove_if(m_currentLayers.begin(),
                                             m_currentLayers.end(),
                                             [pending](auto& u) { return u.get() == pending; }),
                              m_currentLayers.end());
    }
    m_pendingRemoveLayers.clear();
    for (size_t i = 0; i < m_pendingLayers.size(); i++) {
        auto& pending = m_pendingLayers[i];
        Layer* ptr = pending.get();
        m_currentLayers.push_back(std::move(pending));
        ptr->onInit();
    }
    m_pendingLayers.clear();

    m_window->pollEvents();

    auto& input = getInput();

    if ((input.isKeyHeld(Key::Left_alt) && input.isKeyPressed(Key::Enter)) || input.isKeyPressed(Key::F11)) {
        bool fullscreen = m_settings.get<bool>("display.fullscreen", false);
        m_settings.set("display.fullscreen", !fullscreen);
    }

    for (auto& layer : m_currentLayers) layer->update();

    input.getEvents().clear();
}

void App::draw() {
    nvrhi::ICommandList* cmd = m_deviceManager->m_commandList;
    m_renderer->beginFrame();

    nvrhi::utils::ClearColorAttachment(cmd, m_renderer->getFramebuffer(), 0, nvrhi::Color(0.00f));
    nvrhi::utils::ClearDepthStencilAttachment(cmd, m_renderer->getFramebuffer(), 1.0f, 0);

    for (auto& layer : m_currentLayers) layer->draw();

    ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

    for (auto& layer : m_currentLayers) layer->gui();

    cmd->commitBarriers();
    cmd->close();

    m_deviceManager->getDevice()->executeCommandList(cmd);

    m_renderer->endFrame();

    m_deviceManager->getDevice()->runGarbageCollection();
}

App::~App() {
    glfwTerminate();
}

void App::setTargetFPS(int fps) {
    m_targetFPS = fps;
}