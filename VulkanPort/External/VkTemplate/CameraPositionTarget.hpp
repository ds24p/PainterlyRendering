#pragma once

#include "VulkanImage.hpp"

#include <memory>

class CameraPositionTarget {
public:
    CameraPositionTarget(VkDevice device, VkPhysicalDevice physicalDevice, VkExtent2D extent);
    ~CameraPositionTarget();

    CameraPositionTarget(const CameraPositionTarget&) = delete;
    CameraPositionTarget& operator=(const CameraPositionTarget&) = delete;

    VkRenderPass renderPass() const { return renderPass_; }
    VkFramebuffer framebuffer() const { return framebuffer_; }
    VkExtent2D extent() const { return extent_; }
    VkDescriptorImageInfo descriptorInfo() const;

private:
    VkDevice device_;
    VkPhysicalDevice physicalDevice_;
    VkExtent2D extent_;
    VkFormat depthFormat_ = VK_FORMAT_UNDEFINED;
    VkRenderPass renderPass_ = VK_NULL_HANDLE;
    VkFramebuffer framebuffer_ = VK_NULL_HANDLE;
    VkImageView positionView_ = VK_NULL_HANDLE;
    VkImageView depthView_ = VK_NULL_HANDLE;
    VkSampler sampler_ = VK_NULL_HANDLE;
    std::unique_ptr<VulkanImage> positionImage_;
    std::unique_ptr<VulkanImage> depthImage_;

    void createRenderPass();
};
