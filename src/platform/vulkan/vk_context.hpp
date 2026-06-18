#pragma once

#include "VkBootstrap.h"

class VulkanContext {
public:
    VulkanContext(bool enableValidationLayers);
    ~VulkanContext();

    vkb::Instance& getInstance() { return m_instance; }
    bool validationLayersEnabled() const { return m_enableValidationLayers; }
private:
    vkb::Instance m_instance;
    bool m_enableValidationLayers = false;
};