#include "platform/vulkan/vk_device_manager.hpp"
#include "VkBootstrap.h"
#include "nvrhi/validation.h"
#include "spdlog/fmt/bundled/ranges.h"

VulkanDeviceManager::VulkanDeviceManager(VulkanContext& context, VulkanWindow& window)
    : m_context(context) {
    VkSurfaceKHR surface;
    VkResult err = glfwCreateWindowSurface(context.getInstance(), window.getHandle(), NULL, &surface);
    if (err) throw std::runtime_error("Failed to create window surface: " + std::to_string(err));

    vkb::PhysicalDeviceSelector selector{context.getInstance()};

    uint32_t count = 0;
    std::vector<VkPhysicalDevice> devices;
    VkResult res = vkEnumeratePhysicalDevices(context.getInstance(), &count, nullptr);
    devices.resize(count);
    res = vkEnumeratePhysicalDevices(context.getInstance(), &count, devices.data());
    spdlog::info("Found {} devices:", count);
    for (uint32_t i = 0; i < count; i++) {
        VkPhysicalDeviceProperties properties;
        vkGetPhysicalDeviceProperties(devices[i], &properties);
        spdlog::info("- {}", properties.deviceName);
    }

    std::vector<const char*> exts;
    exts.push_back(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    exts.push_back(VK_KHR_TIMELINE_SEMAPHORE_EXTENSION_NAME);
    spdlog::info("Required device extensions: {}", fmt::join(exts, ", "));

    auto features = VkPhysicalDeviceFeatures{};
    features.independentBlend = VK_TRUE;
    auto features12 = VkPhysicalDeviceVulkan12Features{};
    features12.timelineSemaphore = VK_TRUE;
    features12.runtimeDescriptorArray = VK_TRUE;
    features12.descriptorBindingPartiallyBound = VK_TRUE;
    features12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
    features12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
    features12.descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
    auto features13 = VkPhysicalDeviceVulkan13Features{};
    features13.dynamicRendering = VK_TRUE;
    features13.synchronization2 = VK_TRUE;

    auto physRet = selector.set_surface(surface)
                       .set_minimum_version(1, 3)
                       .add_required_extensions(exts)
                       .set_required_features(features)
                       .set_required_features_12(features12)
                       .set_required_features_13(features13)
                       .select();

    if (!physRet) {
        std::string errMsg = "Failed to select physical device: " + physRet.error().message() + "\n";
        for (const auto& reason : physRet.detailed_failure_reasons()) {
            errMsg += reason + "\n";
        }
        throw std::runtime_error(errMsg);
    }

    spdlog::info("Selected device: {}", physRet.value().name);

    vkb::DeviceBuilder device_builder{physRet.value()};
    auto devRet = device_builder.build();
    if (!devRet) throw std::runtime_error("Failed to create device: " + devRet.error().message());
    m_vkbDevice = devRet.value();
    m_vkDevice = m_vkbDevice.device;

    vk::Instance instanceCpp = context.getInstance().instance;
    VULKAN_HPP_DEFAULT_DISPATCHER.init();
    VULKAN_HPP_DEFAULT_DISPATCHER.init(instanceCpp);
    VULKAN_HPP_DEFAULT_DISPATCHER.init(m_vkDevice);

    auto graphicsQueueRet = m_vkbDevice.get_queue(vkb::QueueType::graphics);
    if (!graphicsQueueRet)
        throw std::runtime_error("Failed to get graphics queue: " + graphicsQueueRet.error().message());
    m_graphicsQueue = graphicsQueueRet.value();

    auto graphicsQueueIndexRet = m_vkbDevice.get_queue_index(vkb::QueueType::graphics);
    if (!graphicsQueueIndexRet)
        throw std::runtime_error("Failed to get graphics queue index: " + graphicsQueueIndexRet.error().message());
    uint32_t graphicsQueueIndex = graphicsQueueIndexRet.value();

    nvrhi::vulkan::DeviceDesc deviceDesc;
    deviceDesc.errorCB = &m_messageCallback;
    deviceDesc.physicalDevice = physRet.value();
    deviceDesc.device = m_vkDevice;
    deviceDesc.graphicsQueue = graphicsQueueRet.value();
    deviceDesc.graphicsQueueIndex = graphicsQueueIndex;
    deviceDesc.deviceExtensions = exts.data();
    deviceDesc.numDeviceExtensions = exts.size();

    m_device = nvrhi::vulkan::createDevice(deviceDesc);
    m_commandList = m_device->createCommandList();

    if (context.validationLayersEnabled()) {
        m_device = nvrhi::validation::createValidationLayer(m_device);
    }
}

VulkanDeviceManager::~VulkanDeviceManager() {
    m_device->waitForIdle();
    m_commandList = nullptr;
    vkb::destroy_surface(m_context.getInstance(), m_vkbDevice.surface);
    m_device = nullptr;
    vkb::destroy_device(m_vkbDevice);
}