#pragma once

#include <vulkan/vulkan.h>
#include <vector>
#include <memory>
#include "VulkanImage.hpp"

class VulkanFramebuffer {
public:
    VulkanFramebuffer(VkDevice device,
        VkPhysicalDevice physicalDevice,
        VkRenderPass renderPass,
        const std::vector<VkImageView>& swapchainImageViews,
        VkExtent2D extent,
        VkFormat depthFormat);

    ~VulkanFramebuffer();

    const std::vector<VkFramebuffer>& getFramebuffers() const { return framebuffers; }

private:
    VkDevice device;
    std::vector<VkFramebuffer> framebuffers;
    std::vector<std::unique_ptr<VulkanImage>> depthImages;
    std::vector<VkImageView> depthImageViews;

    void createFramebuffers(VkRenderPass renderPass,
        const std::vector<VkImageView>& swapchainImageViews,
        VkExtent2D extent,
        VkFormat depthFormat,
        VkPhysicalDevice physicalDevice);
};
