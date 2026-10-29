#include "app.hpp"
#include "engine/core/window.hpp"
#include "platform/vulkan/vk_context.hpp"
#include "platform/vulkan/vk_device_manager.hpp"
#include "platform/vulkan/vk_renderer.hpp"
#include "platform/vulkan/vk_window.hpp"
#include "settings.hpp"
#include <chrono>

using Clock = std::chrono::steady_clock;
using TimePoint = std::chrono::steady_clock::time_point;

App* App::s_instance = nullptr;

App::App() {
    assert(!s_instance);
    s_instance = this;

    InitAudioDevice();
    if (!IsAudioDeviceReady()) throw std::runtime_error("Failed to init audio device");
}

std::unique_ptr<App> App::create(GraphicsAPI api) {
    switch (api) {
    case GraphicsAPI::Vulkan: {
#ifdef AXDOOM_DEBUG
        auto context = std::make_unique<VulkanContext>(true);
#else
        auto context = std::make_unique<VulkanContext>(false);
#endif
        auto window = std::make_unique<VulkanWindow>(800, 600, "");
        auto deviceManager = std::make_unique<VulkanDeviceManager>(*context, *window);
        auto assetManager = std::make_unique<AssetManager>(deviceManager.get());
        auto renderer = std::make_unique<VulkanRenderer>(deviceManager.get(), window.get(), assetManager.get());
        auto app = std::unique_ptr<App>(new App());
        app->m_api = api;
        app->m_graphicsContext = std::move(context);
        app->m_window = std::move(window);
        app->m_deviceManager = std::move(deviceManager);
        app->m_assetManager = std::move(assetManager);
        app->m_renderer = std::move(renderer);
        return app;
    }
    default:
        throw std::runtime_error("Unsupported graphics API");
    }
}

void App::run() {
    m_lastFrameTime = Clock::now();
    TimePoint nextFrameTime = m_lastFrameTime;

    int targetFPS = settings::get("display.fps", 0);
    auto sub = settings::addCallback("display.fps", [&targetFPS]() { targetFPS = settings::get("display.fps", 0); });

    FrameContext ctx{m_window->getInput(), 0.0};

    while (!m_window->shouldClose()) {
        if (targetFPS > 0) {
            const auto targetFrameTime = std::chrono::duration<double>(1.0 / static_cast<double>(targetFPS));

            nextFrameTime += std::chrono::duration_cast<Clock::duration>(targetFrameTime);
        }

        const TimePoint now = Clock::now();
        ctx.dt = std::chrono::duration<double>(now - m_lastFrameTime).count();
        m_lastFrameTime = now;

        update(ctx);
        draw(ctx);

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
}

void App::update(const FrameContext& ctx) {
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

    if ((ctx.input.isKeyHeld(Key::Left_alt) && ctx.input.isKeyPressed(Key::Enter)) ||
        ctx.input.isKeyPressed(Key::F11)) {
        bool fullscreen = settings::get<bool>("display.fullscreen", false);
        settings::set("display.fullscreen", !fullscreen);
    }

    for (auto& layer : m_currentLayers) layer->update(ctx);

    ctx.input.getEvents().clear();
}

void App::draw(const FrameContext& ctx) {
    nvrhi::ICommandList* cmd = m_deviceManager->m_commandList;
    if (!m_renderer->beginFrame()) {
        cmd->commitBarriers();
        cmd->close();
        m_deviceManager->getDevice()->executeCommandList(cmd);
        m_deviceManager->getDevice()->runGarbageCollection();
        return;
    }

    nvrhi::utils::ClearColorAttachment(cmd, m_renderer->getSwapchainFramebuffer(), 0, nvrhi::Color(0.00f));
    nvrhi::utils::ClearDepthStencilAttachment(cmd, m_renderer->getSwapchainFramebuffer(), 1.0f, 0);

    for (auto& layer : m_currentLayers) layer->draw(ctx);

#ifdef AXDOOM_DEBUG
    ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);
#endif

    for (auto& layer : m_currentLayers) layer->gui(ctx);

    m_renderer->drawGameplayFramebuffer();

    cmd->commitBarriers();
    cmd->close();

    m_deviceManager->getDevice()->executeCommandList(cmd);

    m_renderer->endFrame(ctx);

    m_deviceManager->getDevice()->runGarbageCollection();
}

App::~App() {
    assert(s_instance);
    CloseAudioDevice();
    s_instance = nullptr;
}

void App::exit() {
    glfwSetWindowShouldClose(m_window->getHandle(), true);
}