#include "VulkanFrameBuffer.hpp"
#include <stdexcept>

VulkanFramebuffer::VulkanFramebuffer(VkDevice device,
    VkPhysicalDevice physicalDevice,
    VkRenderPass renderPass,
    const std::vector<VkImageView>& swapchainImageViews,
    VkExtent2D extent,
    VkFormat depthFormat)
    : device(device) {
    createFramebuffers(renderPass, swapchainImageViews, extent, depthFormat, physicalDevice);
}

VulkanFramebuffer::~VulkanFramebuffer() {
    for (auto framebuffer : framebuffers) {
        if (framebuffer != VK_NULL_HANDLE) vkDestroyFramebuffer(device, framebuffer, nullptr);
    }
    for (auto view : depthImageViews) {
        if (view != VK_NULL_HANDLE) vkDestroyImageView(device, view, nullptr);
    }
}

void VulkanFramebuffer::createFramebuffers(VkRenderPass renderPass,
    const std::vector<VkImageView>& swapchainImageViews,
    VkExtent2D extent,
    VkFormat depthFormat,
    VkPhysicalDevice physicalDevice) {
    framebuffers.resize(swapchainImageViews.size(), VK_NULL_HANDLE);
    depthImages.reserve(swapchainImageViews.size());
    depthImageViews.reserve(swapchainImageViews.size());

    for (size_t i = 0; i < swapchainImageViews.size(); ++i) {
        auto depthImage = std::make_unique<VulkanImage>(device, physicalDevice,
            extent.width, extent.height, depthFormat, VK_IMAGE_TILING_OPTIMAL,
            VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        VkImageView depthView = depthImage->createImageView(depthFormat, VK_IMAGE_ASPECT_DEPTH_BIT);
        VkImageView attachments[] = { swapchainImageViews[i], depthView };

        VkFramebufferCreateInfo framebufferInfo{};
        framebufferInfo.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
        framebufferInfo.renderPass = renderPass;
        framebufferInfo.attachmentCount = 2;
        framebufferInfo.pAttachments = attachments;
        framebufferInfo.width = extent.width;
        framebufferInfo.height = extent.height;
        framebufferInfo.layers = 1;

        VkFramebuffer framebuffer = VK_NULL_HANDLE;
        if (vkCreateFramebuffer(device, &framebufferInfo, nullptr, &framebuffer) != VK_SUCCESS) {
            vkDestroyImageView(device, depthView, nullptr);
            throw std::runtime_error("Failed to create framebuffer!");
        }
        framebuffers[i] = framebuffer;
        depthImageViews.push_back(depthView);
        depthImages.push_back(std::move(depthImage));
    }
}
