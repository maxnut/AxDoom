#include "platform/vulkan/vk_renderer.hpp"
#include "GLFW/glfw3.h"
#include "engine/render/renderer.hpp"
#include "settings.hpp"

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
    m_vsyncMode = settings::get("display.vsync", true) ? VsyncMode::Enabled : VsyncMode::Mailbox;
    settings::addCallback("display.vsync", [this]() {
        m_vsyncMode = settings::get("display.vsync", true) ? VsyncMode::Enabled : VsyncMode::Mailbox;
        m_recreateSwapchain = true;
    });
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

    vkb::SwapchainBuilder swapchainBuilder{m_vkDeviceManager->getVkbDevice()};
    VkSurfaceFormatKHR format = {VK_FORMAT_B8G8R8A8_UNORM, VK_COLOR_SPACE_SRGB_NONLINEAR_KHR};
    auto sOpt =
        swapchainBuilder.set_image_usage_flags(VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT)
            .set_desired_format(format)
            .set_desired_present_mode(convertVsyncMode(m_vsyncMode))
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

    for (auto& acquireSemaphore : m_acquireSemaphores) device.destroySemaphore(acquireSemaphore);
    for (auto& presentSemaphore : m_presentSemaphores) device.destroySemaphore(presentSemaphore);

    m_acquireSemaphores.clear();
    m_presentSemaphores.clear();

    vk::SemaphoreCreateInfo semaphoreInfo;
    for (size_t i = 0; i < m_framebuffers.size(); i++) {
        m_acquireSemaphores.push_back(device.createSemaphore(semaphoreInfo));
        m_presentSemaphores.push_back(device.createSemaphore(semaphoreInfo));
    }

    resizeInternal(m_framebufferSize);
    m_recreateSwapchain = false;

    return true;
}

bool VulkanRenderer::beginFrame() {
    if (m_recreateSwapchain) {
        if (!createSwapchain()) return false;
    }

    auto device = m_vkDeviceManager->getVkDevice();
    auto semaphore = m_acquireSemaphores[m_acquireSemaphoreIndex];

    const uint32_t maxAttempts = 3;

    vk::Result result;
    for (uint32_t i = 0; i < maxAttempts; i++) {
        result = device.acquireNextImageKHR(m_vkSwapchain, UINT64_MAX, semaphore, vk::Fence(), &m_swapChainIndex);
        if ((result == vk::Result::eErrorOutOfDateKHR || result == vk::Result::eSuboptimalKHR) && i < maxAttempts) {
            if(!createSwapchain()) return false;
            semaphore = m_acquireSemaphores[m_acquireSemaphoreIndex];
            continue;
        }
        break;
    }

    if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
        throw std::runtime_error("Failed to acquire swap chain image!");
    }

    m_acquireSemaphoreIndex = (m_acquireSemaphoreIndex + 1) % m_acquireSemaphores.size();

    nvrhi::vulkan::IDevice* nativeDevice =
        m_vkDeviceManager->getDevice()->getNativeObject(nvrhi::ObjectTypes::Nvrhi_VK_Device);
    nativeDevice->queueWaitForSemaphore(nvrhi::CommandQueue::Graphics, semaphore, 0);

    return Renderer::beginFrame();
}

void VulkanRenderer::endFrame() {
    Renderer::endFrame();

    const auto& semaphore = m_presentSemaphores[m_swapChainIndex];

    nvrhi::vulkan::IDevice* nativeDevice =
        m_vkDeviceManager->getDevice()->getNativeObject(nvrhi::ObjectTypes::Nvrhi_VK_Device);
    nativeDevice->queueSignalSemaphore(nvrhi::CommandQueue::Graphics, semaphore, 0);
    nativeDevice->executeCommandLists(nullptr, 0);

    vk::PresentInfoKHR vkPresentInfo;
    vkPresentInfo.waitSemaphoreCount = 1;
    vkPresentInfo.pWaitSemaphores = &semaphore;
    vkPresentInfo.swapchainCount = 1;
    vkPresentInfo.pSwapchains = &m_vkSwapchain;
    vkPresentInfo.pImageIndices = &m_swapChainIndex;

    auto result = m_vkDeviceManager->getGraphicsQueue().presentKHR(&vkPresentInfo);
    if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR) {
        throw std::runtime_error("Failed to present swap chain image!");
    }

    auto device = m_vkDeviceManager->getDevice();
    while (m_framesInFlight.size() >= m_framebuffers.size()) {
        auto query = m_framesInFlight.front();
        m_framesInFlight.pop();

        device->waitEventQuery(query);

        m_queryPool.push_back(query);
    }

    nvrhi::EventQueryHandle query;
    if (!m_queryPool.empty()) {
        query = m_queryPool.back();
        m_queryPool.pop_back();
    } else {
        query = device->createEventQuery();
    }

    device->resetEventQuery(query);
    device->setEventQuery(query, nvrhi::CommandQueue::Graphics);
    m_framesInFlight.push(query);
}

nvrhi::FramebufferHandle VulkanRenderer::getSwapchainFramebuffer() {
    return m_framebuffers.at(m_swapChainIndex);
}

VulkanRenderer::~VulkanRenderer() {
    m_vkDeviceManager->getDevice()->waitForIdle();

    auto device = m_vkDeviceManager->getVkDevice();
    for (auto& acquireSemaphore : m_acquireSemaphores) device.destroySemaphore(acquireSemaphore);
    for (auto& presentSemaphore : m_presentSemaphores) device.destroySemaphore(presentSemaphore);
}

VkPresentModeKHR VulkanRenderer::convertVsyncMode(VsyncMode mode) {
    switch (mode) {
    case VsyncMode::Disabled:
        return VK_PRESENT_MODE_IMMEDIATE_KHR;
    case VsyncMode::Mailbox:
        return VK_PRESENT_MODE_MAILBOX_KHR;
    case VsyncMode::Adaptive:
        return VK_PRESENT_MODE_FIFO_RELAXED_KHR;
    case VsyncMode::Enabled:
        return VK_PRESENT_MODE_FIFO_KHR;
    }
    return VK_PRESENT_MODE_IMMEDIATE_KHR;
}