#pragma once

#include "VkBootstrap.h"
#include "engine/render/renderer.hpp"
#include "engine/core/asset_manager.hpp"
#include "vk_device_manager.hpp"
#include "vulkan/vulkan_core.h"
#include <queue>

class VulkanWindow;

class VulkanRenderer : public Renderer {
public:
    VulkanRenderer(VulkanDeviceManager* deviceManager, VulkanWindow* window, AssetManager* assetManager);
    ~VulkanRenderer();

    void beginFrame() override;
    void endFrame() override;
    void setVsyncMode(VsyncMode mode) override;

    nvrhi::FramebufferHandle getFramebuffer() override;

    void createSwapchain();

private:
    static VkPresentModeKHR convertVsyncMode(VsyncMode mode);

private:
    vkb::Swapchain m_vkbSwapchain;
    vk::SwapchainKHR m_vkSwapchain = VK_NULL_HANDLE;
    std::vector<nvrhi::TextureHandle> m_swapchainImages;
    std::vector<nvrhi::FramebufferHandle> m_framebuffers;
    nvrhi::TextureHandle m_depthBuffer = nullptr;

    std::vector<vk::Semaphore> m_acquireSemaphores;
    std::vector<vk::Semaphore> m_presentSemaphores;

    std::queue<nvrhi::EventQueryHandle> m_framesInFlight;
    std::vector<nvrhi::EventQueryHandle> m_queryPool;

    VulkanDeviceManager* m_vkDeviceManager = nullptr;
    VulkanWindow* m_vkWindow = nullptr;
    uint32_t m_swapChainIndex = 0;
    uint32_t m_acquireSemaphoreIndex = 0;

    bool m_recreateSwapchain = false;
};