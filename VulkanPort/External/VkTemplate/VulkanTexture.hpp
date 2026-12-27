#pragma once

#include "VulkanImage.hpp"

#include <memory>
#include <cstdint>
#include <string>

class VulkanTexture {
public:
    VulkanTexture(VkDevice device,
        VkPhysicalDevice physicalDevice,
        VkQueue graphicsQueue,
        std::uint32_t graphicsQueueFamily,
        const std::string& path);
    ~VulkanTexture();

    VulkanTexture(const VulkanTexture&) = delete;
    VulkanTexture& operator=(const VulkanTexture&) = delete;

    VkDescriptorImageInfo descriptorInfo() const;

private:
    VkDevice device;
    VkPhysicalDevice physicalDevice;
    VkQueue graphicsQueue;
    std::uint32_t graphicsQueueFamily;
    std::unique_ptr<VulkanImage> image;
    VkImageView imageView = VK_NULL_HANDLE;
    VkSampler sampler = VK_NULL_HANDLE;

    void upload(VkBuffer stagingBuffer, std::uint32_t width, std::uint32_t height);
};
