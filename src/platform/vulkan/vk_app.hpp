#pragma once

#include "app.hpp"
#include "vk_context.hpp"

class VulkanApp : public App {
public:
    VulkanApp();
private:
    VulkanContext m_context;
};