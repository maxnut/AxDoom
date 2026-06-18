#include "platform/vulkan/vk_context.hpp"
#include "GLFW/glfw3.h"
#include "spdlog/spdlog.h"
#include "spdlog/fmt/bundled/ranges.h"
#include "vulkan/vulkan_hpp_macros.hpp"
#include "vulkan/vulkan.hpp"
#include <vulkan/vulkan_core.h>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE;

VulkanContext::VulkanContext(bool enableValidationLayers) : m_enableValidationLayers(enableValidationLayers) {
    if(!glfwVulkanSupported()) throw std::runtime_error("Vulkan is not supported");

    uint32_t count = 0;
    const char** extensions = glfwGetRequiredInstanceExtensions(&count);

    std::vector<const char*> exts;
    for(uint32_t i = 0; i < count; i++) {
        exts.push_back(extensions[i]);
    }

    spdlog::info("Required instance extensions: {}", fmt::join(exts, ", "));
    
    vkb::InstanceBuilder builder;
    auto instRet = builder.set_app_name("Hatta")
                        .set_minimum_instance_version(1, 3)
                        .request_validation_layers(enableValidationLayers)
                        .use_default_debug_messenger()
                        .enable_extensions(exts)
                        .build();

    if (!instRet) throw std::runtime_error ("Failed to create Vulkan instance: " + instRet.error().message());
    m_instance = instRet.value();
}

VulkanContext::~VulkanContext() {
    // vkDestroyInstance(m_instance, nullptr);
}