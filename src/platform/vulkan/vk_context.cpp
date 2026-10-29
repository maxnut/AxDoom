#include "platform/vulkan/vk_context.hpp"
#include "VkBootstrap.h"
#include "spdlog/fmt/bundled/ranges.h"

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE;

VulkanContext::VulkanContext(bool enableValidationLayers)
    : m_enableValidationLayers(enableValidationLayers) {
    if (!glfwVulkanSupported()) throw std::runtime_error("Vulkan is not supported");

    uint32_t count = 0;
    const char** extensions = glfwGetRequiredInstanceExtensions(&count);

    std::vector<const char*> exts;
    for (uint32_t i = 0; i < count; i++) {
        exts.push_back(extensions[i]);
    }

    spdlog::info("Required instance extensions: {}", fmt::join(exts, ", "));

    vkb::InstanceBuilder builder;
    auto instRet = builder.set_app_name("AxDoom")
                       .set_minimum_instance_version(1, 3)
                       .request_validation_layers(enableValidationLayers)
                       .use_default_debug_messenger()
                       .enable_extensions(exts)
                       .set_debug_messenger_severity(VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
                       .set_debug_callback([](VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                              VkDebugUtilsMessageTypeFlagsEXT type,
                                              const VkDebugUtilsMessengerCallbackDataEXT* data,
                                              void*) -> VkBool32 {
                           spdlog::error("{}", data->pMessage);
                           return VK_FALSE;
                       })
                       .build();

    if (!instRet) throw std::runtime_error("Failed to create Vulkan instance: " + instRet.error().message());
    m_instance = instRet.value();
}

VulkanContext::~VulkanContext() {
    vkb::destroy_instance(m_instance);
}