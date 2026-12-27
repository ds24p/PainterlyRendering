#pragma once

#include <vulkan/vulkan.h>

class VulkanRenderPass {
public:
    VulkanRenderPass(VkDevice device, VkPhysicalDevice physicalDevice, VkFormat swapchainImageFormat);
    ~VulkanRenderPass();

    VkRenderPass get() const { return renderPass; }
    VkFormat getDepthFormat() const { return depthFormat; }
    static VkFormat findDepthFormat(VkPhysicalDevice physicalDevice);

private:
    VkDevice device;
    VkRenderPass renderPass = VK_NULL_HANDLE;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;

    void createRenderPass(VkFormat swapchainImageFormat);
};
