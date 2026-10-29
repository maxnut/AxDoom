#pragma once

#include "engine/core/device_manager.hpp"
#include "vk_context.hpp"
#include "vk_window.hpp"

class VulkanDeviceManager : public DeviceManager {
public:
    VulkanDeviceManager(VulkanContext& context, VulkanWindow& window);
    ~VulkanDeviceManager();

    vk::Device& getVkDevice() { return m_vkDevice; }
    vkb::Device& getVkbDevice() { return m_vkbDevice; }
    vk::Queue getGraphicsQueue() { return m_graphicsQueue; }

private:
    vk::Device m_vkDevice = VK_NULL_HANDLE;
    vkb::Device m_vkbDevice;
    vk::Queue m_graphicsQueue = VK_NULL_HANDLE;

    VulkanContext& m_context;
};