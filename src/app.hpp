#pragma once

#include "engine/core/device_manager.hpp"
#include "engine/core/graphics_context.hpp"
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
    static std::unique_ptr<App> create(GraphicsAPI api);

    static App* get() {
        assert(s_instance && "Instance not set");
        return s_instance;
    }

    ~App();

    void run();
    void exit();

    Window* getWindow() { return m_window.get(); }
    DeviceManager* getDeviceManager() { return m_deviceManager.get(); }
    Renderer* getRenderer() { return m_renderer.get(); }
    AssetManager* getAssetManager() { return m_assetManager.get(); }
    MusicManager& getMusicManager() { return m_musicManager; }
    GraphicsAPI getGraphicsAPI() const { return m_api; }
    void addLayer(std::unique_ptr<Layer> layer) { m_pendingLayers.push_back(std::move(layer)); }
    void removeLayer(Layer* layer) { m_pendingRemoveLayers.push_back(layer); }

protected:
    App();

    virtual void update(const FrameContext& ctx);
    virtual void draw(const FrameContext& ctx);

protected:
    std::unique_ptr<GraphicsContext> m_graphicsContext = nullptr;
    std::unique_ptr<Window> m_window = nullptr;
    std::unique_ptr<DeviceManager> m_deviceManager = nullptr;
    std::unique_ptr<Renderer> m_renderer = nullptr;
    std::unique_ptr<AssetManager> m_assetManager = nullptr;
    std::vector<std::unique_ptr<Layer>> m_currentLayers;
    std::vector<std::unique_ptr<Layer>> m_pendingLayers;
    std::vector<Layer*> m_pendingRemoveLayers;
    MusicManager m_musicManager;

    std::chrono::steady_clock::time_point m_lastFrameTime{};
    GraphicsAPI m_api;

    static App* s_instance;
};