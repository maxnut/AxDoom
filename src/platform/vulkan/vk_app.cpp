#include "platform/vulkan/vk_app.hpp"
#include "platform/vulkan/vk_device_manager.hpp"
#include "platform/vulkan/vk_renderer.hpp"
#include "platform/vulkan/vk_window.hpp"
#include "utils.hpp"

#ifdef DSDAPP_DEBUG
VulkanApp::VulkanApp() : m_context(true) {
#else
VulkanApp::VulkanApp() : m_context(false) {
#endif
    m_api = GraphicsAPI::Vulkan;
    m_window = std::make_unique<VulkanWindow>(800, 600, "");
    m_deviceManager = std::make_unique<VulkanDeviceManager>(m_context, (VulkanWindow&)*m_window);
    m_assetManager = std::make_unique<AssetManager>(m_deviceManager.get());
    m_renderer = std::make_unique<VulkanRenderer>((VulkanDeviceManager*)m_deviceManager.get(), (VulkanWindow*)m_window.get(), m_assetManager.get());
    
    m_settings.loadSettings(utils::getAppDirectory(utils::AppDirectory::Config) / "settings.json");
    m_settings.addCallback("display.fullscreen",
                           [&]() { m_window->setFullscreen(m_settings.get<bool>("display.fullscreen")); });
    m_window->setFullscreen(m_settings.get<bool>("display.fullscreen", false));
}