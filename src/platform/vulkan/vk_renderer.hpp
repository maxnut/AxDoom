#pragma once

#include "VkBootstrap.h"
#include "engine/render/renderer.hpp"
#include "engine/core/asset_manager.hpp"
#include "vk_device_manager.hpp"
#include <queue>

class VulkanWindow;

class VulkanRenderer : public Renderer {
public:
    VulkanRenderer(VulkanDeviceManager* deviceManager, VulkanWindow* window, AssetManager* assetManager);
    ~VulkanRenderer();

    bool beginFrame() override;
    void endFrame(const FrameContext& ctx) override;

    nvrhi::FramebufferHandle getSwapchainFramebuffer() override;

    bool createSwapchain();

private:
    static constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

    vkb::Swapchain m_vkbSwapchain;
    vk::SwapchainKHR m_vkSwapchain = VK_NULL_HANDLE;
    std::vector<nvrhi::TextureHandle> m_swapchainImages;
    std::vector<nvrhi::FramebufferHandle> m_framebuffers;
    nvrhi::TextureHandle m_depthBuffer = nullptr;

    std::array<vk::Semaphore, MAX_FRAMES_IN_FLIGHT> m_acquireSemaphores;
    std::array<nvrhi::EventQueryHandle, MAX_FRAMES_IN_FLIGHT> m_frameFences;
    std::vector<vk::Semaphore> m_presentSemaphores;

    VulkanDeviceManager* m_vkDeviceManager = nullptr;
    VulkanWindow* m_vkWindow = nullptr;
    
    uint32_t m_currentFrameIndex = 0;
    uint32_t m_swapChainIndex = 0;
    glm::ivec2 m_framebufferSize{1};

    bool m_recreateSwapchain = false;
};