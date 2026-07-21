#pragma once

#include "engine/core/audio.hpp"
#include "engine/core/device_manager.hpp"
#include "engine/render/renderer.hpp"
#include "engine/core/asset_manager.hpp"
#include "engine/core/window.hpp"
#include "engine/core/layer.hpp"
#include "music/music_manager.hpp"

#include <chrono>

// only vulkan for now
enum class GraphicsAPI { Vulkan = 0 };

class App {
public:
    static void setup(GraphicsAPI api);
    static App* get() {
        assert(s_instance && "Instance not set. Forgot to call setup?");
        return s_instance.get();
    }

    ~App();

    void run();
    void exit();

    Window* getWindow() { return m_window.get(); }
    Input& getInput() { return m_window->getInput(); }
    DeviceManager* getDeviceManager() { return m_deviceManager.get(); }
    Renderer* getRenderer() { return m_renderer.get(); }
    AssetManager* getAssetManager() { return m_assetManager.get(); }
    Audio& getAudio() { return m_audio; }
    MusicManager& getMusicManager() { return m_musicManager; }
    double getDeltaTime() const { return m_deltaTime; }
    GraphicsAPI getGraphicsAPI() const { return m_api; }
    void setTargetFPS(int fps);
    int getTargetFPS() const { return m_targetFPS; }
    void setVsyncMode(VsyncMode mode) { m_renderer->setVsyncMode(mode); }
    VsyncMode getVsyncMode() const { return m_renderer->getVsyncMode(); }
    void addLayer(std::unique_ptr<Layer> layer) { m_pendingLayers.push_back(std::move(layer)); }
    void removeLayer(Layer* layer) { m_pendingRemoveLayers.push_back(layer); }

protected:
    App();

    virtual void update();
    virtual void draw();

protected:
    std::unique_ptr<Window> m_window = nullptr;
    std::unique_ptr<DeviceManager> m_deviceManager = nullptr;
    std::unique_ptr<Renderer> m_renderer = nullptr;
    std::unique_ptr<AssetManager> m_assetManager = nullptr;
    std::vector<std::unique_ptr<Layer>> m_currentLayers;
    std::vector<std::unique_ptr<Layer>> m_pendingLayers;
    std::vector<Layer*> m_pendingRemoveLayers;
    Audio m_audio;
    MusicManager m_musicManager;

    std::chrono::steady_clock::time_point m_lastFrameTime{};
    double m_deltaTime = 0.0f;
    int m_targetFPS = 0; // 0 = uncapped
    GraphicsAPI m_api;

    static std::unique_ptr<App> s_instance;
};