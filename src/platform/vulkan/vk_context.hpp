#pragma once

#include "engine/core/graphics_context.hpp"
#include "VkBootstrap.h"

class VulkanContext : public GraphicsContext {
public:
    VulkanContext(bool enableValidationLayers);
    ~VulkanContext() override;

    vkb::Instance& getInstance() { return m_instance; }
    bool validationLayersEnabled() const { return m_enableValidationLayers; }
private:
    vkb::Instance m_instance;
    bool m_enableValidationLayers = false;
};