#pragma once

#include <vulkan/vulkan.h>
#include <vector>
#include <string>
#include <optional>
#include <functional>
#include <cstddef>
#include <span>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "VulkanWindow.hpp"
#include "VulkanInstance.hpp"
#include "VulkanDevice.hpp"
#include "VulkanSwapChain.hpp"
#include "VulkanRenderPass.hpp"
#include "VulkanFrameBuffer.hpp"
#include "VulkanPipeline.hpp"
#include "VulkanCommand.hpp"
#include "VulkanSync.hpp"
#include "Camera.hpp"
#include "Mesh.hpp"
#include "VulkanBuffer.hpp"
#include "VulkanTexture.hpp"
#include "CameraPositionTarget.hpp"

#include <memory>

constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;


class VulkanContext {
public:
    struct Frame {
        Mesh& sourceMesh;
        Mesh& renderMesh;
        bool usesParticleMesh;
        Camera& camera;
        glm::mat4 model;
        // Optional caller-owned bytes, valid through drawFrame.
        std::span<const std::byte> uniforms{};
    };

    VulkanContext(uint32_t width, uint32_t height, const char* title,
        std::optional<std::string> preferredDeviceName = std::nullopt, VkDeviceSize uniformSize = 0);
    ~VulkanContext();
    void run(const std::function<Frame()>& buildFrame);
    void waitIdle() const;
    VkDevice getDevice() const { return device->getDevice(); }
    VkPhysicalDevice getPhysicalDevice() const { return device->getPhysicalDevice(); }
    const std::string& getDeviceName() const { return deviceName; }
    void setWindowTitle(const char* windowTitle) { glfwSetWindowTitle(window, windowTitle); }

private:
    void init(const std::optional<std::string>& preferredDeviceName);
    void drawFrame(const Frame& frame);
    void initImGui();
    void cleanup();

    uint32_t width, height;
    const char* title;
    VkDeviceSize uniformSize;
    uint32_t currentFrame = 0;

    GLFWwindow* window = nullptr;

    VulkanWindow* vulkanWindow = nullptr;
    VulkanInstance* instance = nullptr;
    VulkanDevice* device = nullptr;
    VulkanSwapchain* swapchain = nullptr;
    VulkanRenderPass* renderPass = nullptr;
    VulkanFramebuffer* framebuffer = nullptr;
    VulkanPipeline* pipeline = nullptr;
    VulkanPipeline* strokePipeline = nullptr;
    VulkanPipeline* positionPipeline = nullptr;
    VulkanCommand* command = nullptr;
    VulkanSync* sync = nullptr;

    // 🔥 Added for Uniform Buffers and Descriptor Sets
    std::vector<VulkanBuffer*> uniformBuffers;
    std::vector<std::unique_ptr<VulkanTexture>> brushTextures;
    std::vector<std::unique_ptr<CameraPositionTarget>> positionTargets;
    VkDescriptorPool descriptorPool = VK_NULL_HANDLE;
    std::vector<VkDescriptorSet> descriptorSets;
    bool imguiInitialized = false;
    std::string deviceName;
};
