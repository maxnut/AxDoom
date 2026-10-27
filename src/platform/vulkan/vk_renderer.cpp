#include "platform/vulkan/vk_renderer.hpp"
#include "GLFW/glfw3.h"
#include "engine/render/renderer.hpp"
#include "settings.hpp"
#include "vulkan/vulkan.hpp"

VulkanRenderer::VulkanRenderer(VulkanDeviceManager* deviceManager, VulkanWindow* window, AssetManager* assetManager)
    : Renderer(deviceManager, assetManager)
    , m_vkDeviceManager(deviceManager)
    , m_vkWindow(window) {
    glfwSetWindowUserPointer(window->getHandle(), this);
    glfwSetFramebufferSizeCallback(window->getHandle(), [](GLFWwindow* window, int w, int h) {
        // i hate this
        VulkanRenderer* thiz = (VulkanRenderer*)glfwGetWindowUserPointer(window);
        thiz->m_recreateSwapchain = true;
        thiz->m_framebufferSize = {w, h};
    });
    settings::addCallback("display.vsync", [this]() { m_recreateSwapchain = true; });
    glfwGetFramebufferSize(window->getHandle(), &m_framebufferSize.x, &m_framebufferSize.y);
    createSwapchain();
}

bool VulkanRenderer::createSwapchain() {
    if (m_framebufferSize.x == 0 || m_framebufferSize.y == 0) {
        return false;
    }

    m_vkDeviceManager->getDevice()->waitForIdle();

    if (m_vkSwapchain) {
        m_vkDeviceManager->getVkDevice().destroySwapchainKHR(m_vkSwapchain);
        m_vkSwapchain = VK_NULL_HANDLE;
    }

    uint32_t modeCount = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(m_vkDeviceManager->getVkbDevice().physical_device,
                                              m_vkDeviceManager->getVkbDevice().surface,
                                              &modeCount,
                                              nullptr);
    std::vector<VkPresentModeKHR> presentModes(modeCount);
    vkGetPhysicalDeviceSurfacePresentModesKHR(m_vkDeviceManager->getVkbDevice().physical_device,
                                              m_vkDeviceManager->getVkbDevice().surface,
                                              &modeCount,
                                              presentModes.data());

    const bool supportsImmediate = std::any_of(presentModes.begin(), presentModes.end(), [](VkPresentModeKHR mode) {
        return mode == VK_PRESENT_MODE_IMMEDIATE_KHR;
    });

    const vk::PresentModeKHR unthrottledMode =
        supportsImmediate ? vk::PresentModeKHR::eImmediate : vk::PresentModeKHR::eMailbox;
    const vk::PresentModeKHR mode = settings::get("display.vsync", true) ? vk::PresentModeKHR::eFifo : unthrottledMode;

    vkb::SwapchainBuilder swapchainBuilder{m_vkDeviceManager->getVkbDevice()};
    VkSurfaceFormatKHR format = {VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
    auto sOpt =
        swapchainBuilder.set_image_usage_flags(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)
            .set_desired_format(format)
            .set_desired_present_mode(static_cast<VkPresentModeKHR>(mode))
            .set_desired_extent(m_framebufferSize.x, m_framebufferSize.y)
            .build();

    if (!sOpt.has_value()) {
        spdlog::error("Swapchain creation failed with error {}", sOpt.error().message());
        for (auto& err : sOpt.detailed_failure_reasons()) {
            spdlog::error(err);
        }
        abort();
        return false;
    }

    auto extents = sOpt.value().extent;
    if (extents.width == 0 || extents.height == 0) {
        return false;
    }

    m_vkbSwapchain = sOpt.value();
    m_vkSwapchain = m_vkbSwapchain.swapchain;

    m_swapchainImages.clear();
    m_swapchainImages.reserve(m_vkbSwapchain.get_images().value().size());
    for (VkImage image : m_vkbSwapchain.get_images().value()) {
        nvrhi::TextureDesc texDesc;
        texDesc.setFormat(nvrhi::Format::BGRA8_UNORM)
            .setDimension(nvrhi::TextureDimension::Texture2D)
            .enableAutomaticStateTracking(nvrhi::ResourceStates::Present)
            .setWidth(m_vkbSwapchain.extent.width)
            .setHeight(m_vkbSwapchain.extent.height)
            .setDebugName("Swap Chain Image")
            .setIsRenderTarget(true);

        nvrhi::TextureHandle handle =
            m_vkDeviceManager->getDevice()->createHandleForNativeTexture(nvrhi::ObjectTypes::VK_Image, image, texDesc);

        m_swapchainImages.push_back(handle);
    }

    nvrhi::TextureDesc depthDesc;
    depthDesc.dimension = nvrhi::TextureDimension::Texture2D;
    depthDesc.width = m_vkbSwapchain.extent.width;
    depthDesc.height = m_vkbSwapchain.extent.height;
    depthDesc.format = nvrhi::Format::D32;
    depthDesc.isRenderTarget = true;
    depthDesc.keepInitialState = true;
    depthDesc.debugName = "DepthBuffer";
    depthDesc.enableAutomaticStateTracking(nvrhi::ResourceStates::DepthWrite);

    m_depthBuffer = m_vkDeviceManager->getDevice()->createTexture(depthDesc);

    m_framebuffers.clear();
    m_framebuffers.reserve(m_swapchainImages.size());

    for (auto& tex : m_swapchainImages) {
        nvrhi::FramebufferDesc fbDesc;
        fbDesc.addColorAttachment(tex);
        fbDesc.setDepthAttachment(m_depthBuffer);
        m_framebuffers.push_back(m_vkDeviceManager->getDevice()->createFramebuffer(fbDesc));
    }

    auto device = m_vkDeviceManager->getVkDevice();

    // 1. Destroy old semaphores
    for (auto& s : m_acquireSemaphores)
        if (s) device.destroySemaphore(s);
    for (auto& s : m_presentSemaphores)
        if (s) device.destroySemaphore(s);

    m_presentSemaphores.clear();

    vk::SemaphoreCreateInfo semaphoreInfo;

    // 2. Allocate acquire semaphores & fences per frame-in-flight
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        m_acquireSemaphores[i] = device.createSemaphore(semaphoreInfo);
        if (!m_frameFences[i]) {
            m_frameFences[i] = m_vkDeviceManager->getDevice()->createEventQuery();
        }
    }

    // 3. Allocate present semaphores per SWAPCHAIN IMAGE
    m_presentSemaphores.resize(m_swapchainImages.size());
    for (size_t i = 0; i < m_swapchainImages.size(); i++) {
        m_presentSemaphores[i] = device.createSemaphore(semaphoreInfo);
    }

    resizeInternal(m_framebufferSize);
    m_recreateSwapchain = false;

    return true;
}

bool VulkanRenderer::beginFrame() {
    auto device = m_vkDeviceManager->getDevice();
    auto vkDevice = m_vkDeviceManager->getVkDevice();

    // 1. Wait until the GPU has completely finished the frame previously using this slot
    if (m_frameFences[m_currentFrameIndex]) {
        device->waitEventQuery(m_frameFences[m_currentFrameIndex]);
        device->resetEventQuery(m_frameFences[m_currentFrameIndex]);
    }

    if (m_recreateSwapchain) {
        if (!createSwapchain()) return false;
    }

    // 2. Guaranteed safe to use this semaphore now
    auto semaphore = m_acquireSemaphores[m_currentFrameIndex];

    const uint32_t maxAttempts = 3;
    vk::Result result;
    for (uint32_t i = 0; i < maxAttempts; i++) {
        result = vkDevice.acquireNextImageKHR(m_vkSwapchain, UINT64_MAX, semaphore, vk::Fence(), &m_swapChainIndex);
        if ((result == vk::Result::eErrorOutOfDateKHR || result == vk::Result::eSuboptimalKHR) && i < maxAttempts) {
            if (!createSwapchain()) return false;
            semaphore = m_acquireSemaphores[m_currentFrameIndex];
            continue;
        }
        break;
    }

    if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
        throw std::runtime_error("Failed to acquire swap chain image!");
    }

    nvrhi::vulkan::IDevice* nativeDevice =
        m_vkDeviceManager->getDevice()->getNativeObject(nvrhi::ObjectTypes::Nvrhi_VK_Device);
    nativeDevice->queueWaitForSemaphore(nvrhi::CommandQueue::Graphics, semaphore, 0);

    return Renderer::beginFrame();
}

void VulkanRenderer::endFrame() {
    Renderer::endFrame();

    // Use the semaphore tied specifically to this acquired swapchain image
    const auto& semaphore = m_presentSemaphores[m_swapChainIndex];

    nvrhi::vulkan::IDevice* nativeDevice =
        m_vkDeviceManager->getDevice()->getNativeObject(nvrhi::ObjectTypes::Nvrhi_VK_Device);
    nativeDevice->queueSignalSemaphore(nvrhi::CommandQueue::Graphics, semaphore, 0);
    nativeDevice->executeCommandLists(nullptr, 0);

    // Track frame completion for the current frame-in-flight slot
    auto device = m_vkDeviceManager->getDevice();
    device->setEventQuery(m_frameFences[m_currentFrameIndex], nvrhi::CommandQueue::Graphics);

    vk::PresentInfoKHR vkPresentInfo;
    vkPresentInfo.waitSemaphoreCount = 1;
    vkPresentInfo.pWaitSemaphores = &semaphore;
    vkPresentInfo.swapchainCount = 1;
    vkPresentInfo.pSwapchains = &m_vkSwapchain;
    vkPresentInfo.pImageIndices = &m_swapChainIndex;

    auto result = m_vkDeviceManager->getGraphicsQueue().presentKHR(&vkPresentInfo);
    if (result == vk::Result::eErrorOutOfDateKHR || result == vk::Result::eSuboptimalKHR) {
        m_recreateSwapchain = true;
    } else if (result != vk::Result::eSuccess) {
        throw std::runtime_error("Failed to present swap chain image!");
    }

    // Advance the frame-in-flight slot
    m_currentFrameIndex = (m_currentFrameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
}

nvrhi::FramebufferHandle VulkanRenderer::getSwapchainFramebuffer() {
    return m_framebuffers.at(m_swapChainIndex);
}

VulkanRenderer::~VulkanRenderer() {
    m_vkDeviceManager->getDevice()->waitForIdle();

    auto device = m_vkDeviceManager->getVkDevice();
    for (auto& s : m_acquireSemaphores)
        if (s) device.destroySemaphore(s);
    for (auto& s : m_presentSemaphores)
        if (s) device.destroySemaphore(s);
}