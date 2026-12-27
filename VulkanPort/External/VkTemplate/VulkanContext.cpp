#include "VulkanContext.hpp"
#include "Input.hpp"
#include "Utils.hpp"
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_vulkan.h>
#include <imgui.h>
#include <stdexcept>
#include <iostream>
#include <array>
#include <glm/gtc/matrix_transform.hpp>

struct MVP {
    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 proj;
};

VulkanContext::VulkanContext(uint32_t w, uint32_t h, const char* t,
    std::optional<std::string> preferredDeviceName, VkDeviceSize uniformSize)
    : width(w), height(h), title(t), uniformSize(uniformSize ? uniformSize : sizeof(MVP)) {
    try {
        init(preferredDeviceName);
    } catch (...) {
        cleanup();
        throw;
    }
}

VulkanContext::~VulkanContext() {
    cleanup();
}

void VulkanContext::init(const std::optional<std::string>& preferredDeviceName) {
    LOG_INFO("Initializing Vulkan Context...");

    vulkanWindow = new VulkanWindow(width, height, title);
    window = vulkanWindow->getGLFWWindow();
    Input::init(window);

    // Keep validation optional so the demo runs without the SDK validation layer.
    instance = new VulkanInstance(false);
    vulkanWindow->createAndGetSurface(instance->getInstance());

    device = new VulkanDevice(instance->getInstance(), vulkanWindow->getSurface(), preferredDeviceName);
    VkPhysicalDeviceProperties physicalDeviceProperties{};
    vkGetPhysicalDeviceProperties(device->getPhysicalDevice(), &physicalDeviceProperties);
    deviceName = physicalDeviceProperties.deviceName;
    constexpr std::array brushNames{"stroke1", "stroke2", "stroke3", "stroke4", "stroke5"};
    brushTextures.reserve(brushNames.size());
    for (const char* brushName : brushNames) {
        const auto texturePath = std::string(VULKAN_BRUSH_TEXTURE_DIR) + "/" + brushName + ".png";
        brushTextures.push_back(std::make_unique<VulkanTexture>(device->getDevice(),
            device->getPhysicalDevice(), device->getGraphicsQueue(),
            device->getGraphicsQueueFamilyIndex(), texturePath));
    }
    swapchain = new VulkanSwapchain(device->getPhysicalDevice(), device->getDevice(), vulkanWindow->getSurface(), width, height);
    positionTargets.reserve(MAX_FRAMES_IN_FLIGHT);
    for (uint32_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        positionTargets.push_back(std::make_unique<CameraPositionTarget>(device->getDevice(),
            device->getPhysicalDevice(), swapchain->getExtent()));
    }
    renderPass = new VulkanRenderPass(device->getDevice(), device->getPhysicalDevice(), swapchain->getImageFormat());
    framebuffer = new VulkanFramebuffer(device->getDevice(), device->getPhysicalDevice(), renderPass->get(),
    swapchain->getImageViews(), swapchain->getExtent(), renderPass->getDepthFormat());

    pipeline = new VulkanPipeline(
        device->getDevice(),
        swapchain->getExtent(),
        renderPass->get(),
        std::string(VULKAN_CUBE_SHADER_DIR) + "/vert.spv",
        std::string(VULKAN_CUBE_SHADER_DIR) + "/frag.spv"
    );
    strokePipeline = new VulkanPipeline(device->getDevice(), swapchain->getExtent(),
        renderPass->get(), std::string(VULKAN_CUBE_SHADER_DIR) + "/vert.spv",
        std::string(VULKAN_CUBE_SHADER_DIR) + "/frag.spv", VulkanPipelineMode::Strokes);
    positionPipeline = new VulkanPipeline(device->getDevice(), swapchain->getExtent(),
        positionTargets.front()->renderPass(),
        std::string(VULKAN_CUBE_SHADER_DIR) + "/camera-position.vert.spv",
        std::string(VULKAN_CUBE_SHADER_DIR) + "/camera-position.frag.spv",
        VulkanPipelineMode::CameraPosition);

    // Create Uniform Buffers
    const VkDeviceSize bufferSize = uniformSize;
    uniformBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        uniformBuffers[i] = new VulkanBuffer(
            device->getDevice(),
            device->getPhysicalDevice(),
            bufferSize,
            VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
        );
    }

    // Create Descriptor Pool
    const VkDescriptorPoolSize poolSizes[] = {
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT)},
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            static_cast<uint32_t>(MAX_FRAMES_IN_FLIGHT * (brushTextures.size() + 1))}
    };

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    poolInfo.poolSizeCount = static_cast<uint32_t>(std::size(poolSizes));
    poolInfo.pPoolSizes = poolSizes;
    poolInfo.maxSets = MAX_FRAMES_IN_FLIGHT;

    if (vkCreateDescriptorPool(device->getDevice(), &poolInfo, nullptr, &descriptorPool) != VK_SUCCESS) {
        descriptorPool = VK_NULL_HANDLE;
        throw std::runtime_error("Failed to create descriptor pool");
    }

    // Create Descriptor Sets
    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, pipeline->getDescriptorSetLayout());

    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    allocInfo.descriptorPool = descriptorPool;
    allocInfo.descriptorSetCount = MAX_FRAMES_IN_FLIGHT;
    allocInfo.pSetLayouts = layouts.data();

    descriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    if (vkAllocateDescriptorSets(device->getDevice(), &allocInfo, descriptorSets.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate descriptor sets");
    }

    for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        VkDescriptorBufferInfo bufferInfo{};
        bufferInfo.buffer = uniformBuffers[i]->getBuffer();
        bufferInfo.offset = 0;
        bufferInfo.range = bufferSize;

        std::array<VkDescriptorImageInfo, 5> imageInfos{};
        for (std::size_t brush = 0; brush < brushTextures.size(); ++brush) {
            imageInfos[brush] = brushTextures[brush]->descriptorInfo();
        }
        const auto positionImageInfo = positionTargets[i]->descriptorInfo();
        VkWriteDescriptorSet descriptorWrites[3]{};
        descriptorWrites[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[0].dstSet = descriptorSets[i];
        descriptorWrites[0].dstBinding = 0;
        descriptorWrites[0].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        descriptorWrites[0].descriptorCount = 1;
        descriptorWrites[0].pBufferInfo = &bufferInfo;
        descriptorWrites[1].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[1].dstSet = descriptorSets[i];
        descriptorWrites[1].dstBinding = 1;
        descriptorWrites[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorWrites[1].descriptorCount = static_cast<uint32_t>(imageInfos.size());
        descriptorWrites[1].pImageInfo = imageInfos.data();
        descriptorWrites[2].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        descriptorWrites[2].dstSet = descriptorSets[i];
        descriptorWrites[2].dstBinding = 2;
        descriptorWrites[2].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        descriptorWrites[2].descriptorCount = 1;
        descriptorWrites[2].pImageInfo = &positionImageInfo;
        vkUpdateDescriptorSets(device->getDevice(), 3, descriptorWrites, 0, nullptr);
    }

    command = new VulkanCommand(
        device->getDevice(),
        device->getGraphicsQueueFamilyIndex(),
        renderPass->get(),
        swapchain->getExtent(),
        framebuffer->getFramebuffers(),
        pipeline->get()
    );

    sync = new VulkanSync(device->getDevice(), MAX_FRAMES_IN_FLIGHT,
        swapchain->getImageViews().size());
    initImGui();

    LOG_INFO("Vulkan Context Initialized.");
}

void VulkanContext::run(const std::function<Frame()>& buildFrame) {
    try {
        while (!vulkanWindow->shouldClose()) {
            vulkanWindow->pollEvents();
            ImGui_ImplVulkan_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
            const auto frame = buildFrame();
            ImGui::Render();
            drawFrame(frame);
        }
    } catch (...) {
        // App-owned meshes may be destroyed as soon as run unwinds.
        vkDeviceWaitIdle(device->getDevice());
        throw;
    }
    waitIdle();
}

void VulkanContext::waitIdle() const {
    const auto result = vkDeviceWaitIdle(device->getDevice());
    if (result != VK_SUCCESS) {
        throw std::runtime_error("device idle wait failed (" + std::to_string(result) + ")");
    }
}

void VulkanContext::initImGui() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    if (!ImGui_ImplGlfw_InitForVulkan(window, true)) {
        ImGui::DestroyContext();
        throw std::runtime_error("Failed to initialize ImGui GLFW backend");
    }

    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = VK_API_VERSION_1_3;
    info.Instance = instance->getInstance();
    info.PhysicalDevice = device->getPhysicalDevice();
    info.Device = device->getDevice();
    info.QueueFamily = device->getGraphicsQueueFamilyIndex();
    info.Queue = device->getGraphicsQueue();
    info.DescriptorPoolSize = 1000;
    info.MinImageCount = static_cast<uint32_t>(swapchain->getImageViews().size());
    info.ImageCount = static_cast<uint32_t>(swapchain->getImageViews().size());
    info.PipelineInfoMain.RenderPass = renderPass->get();
    info.PipelineInfoMain.Subpass = 0;
    info.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
    if (!ImGui_ImplVulkan_Init(&info)) {
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        throw std::runtime_error("Failed to initialize ImGui Vulkan backend");
    }
    imguiInitialized = true;
}

void VulkanContext::drawFrame(const Frame& frame) {
    const auto size = frame.uniforms.empty() ? sizeof(MVP) : frame.uniforms.size_bytes();
    if (size != uniformSize) {
        throw std::invalid_argument("Frame uniform size does not match the uniform buffer");
    }
    size_t frameIndex = currentFrame;

    sync->waitForFrame(frameIndex);

    uint32_t imageIndex;
    VkResult result = vkAcquireNextImageKHR(
        device->getDevice(),
        swapchain->getSwapchain(),
        UINT64_MAX,
        sync->getImageAvailableSemaphore(frameIndex),
        VK_NULL_HANDLE,
        &imageIndex
    );

    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
        LOG_WARN("Swapchain out of date — skipping frame.");
        return;
    }

    if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
        throw std::runtime_error("Failed to acquire swapchain image: " + std::to_string(result));
    }
    sync->waitForImage(imageIndex);
    if (frame.uniforms.empty()) {
        const MVP mvp{frame.model, frame.camera.getViewMatrix(), frame.camera.getProjectionMatrix()};
        uniformBuffers[frameIndex]->copyData(&mvp, sizeof(MVP));
    } else {
        uniformBuffers[frameIndex]->copyData(frame.uniforms.data(), size);
    }

    command->recordCommandBuffer(
        imageIndex,
        frame.sourceMesh,
        frame.renderMesh,
        frame.usesParticleMesh,
        *positionTargets[frameIndex],
        positionPipeline->get(), positionPipeline->getLayout(),
        pipeline->get(), pipeline->getLayout(),
        strokePipeline->get(), strokePipeline->getLayout(),
        descriptorSets[frameIndex]
    );

    VkSubmitInfo submitInfo{};
    submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

    VkSemaphore waitSemaphores[] = { sync->getImageAvailableSemaphore(frameIndex) };
    VkPipelineStageFlags waitStages[] = { VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT };
    submitInfo.waitSemaphoreCount = 1;
    submitInfo.pWaitSemaphores = waitSemaphores;
    submitInfo.pWaitDstStageMask = waitStages;

    VkCommandBuffer cmd = command->getCommandBuffer(imageIndex);
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &cmd;

    VkSemaphore signalSemaphores[] = { sync->getRenderFinishedSemaphore(imageIndex) };
    submitInfo.signalSemaphoreCount = 1;
    submitInfo.pSignalSemaphores = signalSemaphores;

    sync->resetFence(frameIndex);
    result = vkQueueSubmit(device->getGraphicsQueue(), 1, &submitInfo, sync->getInFlightFence(frameIndex));
    if (result != VK_SUCCESS) {
        throw std::runtime_error("Failed to submit indexed draw: " + std::to_string(result));
    }
    sync->trackImageSubmission(imageIndex, frameIndex);

    VkPresentInfoKHR presentInfo{};
    presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    presentInfo.waitSemaphoreCount = 1;
    presentInfo.pWaitSemaphores = signalSemaphores;
    VkSwapchainKHR swapchains[] = { swapchain->getSwapchain() };
    presentInfo.swapchainCount = 1;
    presentInfo.pSwapchains = swapchains;
    presentInfo.pImageIndices = &imageIndex;

    result = vkQueuePresentKHR(device->getPresentQueue(), &presentInfo);
    if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
        LOG_WARN("Swapchain suboptimal or outdated — recreate needed");
    } else if (result != VK_SUCCESS) {
        throw std::runtime_error("Failed to present swapchain image: " + std::to_string(result));
    }

    currentFrame = (currentFrame + 1) % MAX_FRAMES_IN_FLIGHT;
}

void VulkanContext::cleanup() {
    LOG_INFO("Cleaning up...");

    if (device) vkDeviceWaitIdle(device->getDevice());

    if (imguiInitialized) {
        ImGui_ImplVulkan_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }
    delete command;
    if (descriptorPool) vkDestroyDescriptorPool(device->getDevice(), descriptorPool, nullptr);
    brushTextures.clear();
    delete positionPipeline;
    delete strokePipeline;
    delete pipeline;
    positionTargets.clear();
    for (auto buf : uniformBuffers) {
        delete buf;
    }

    delete sync;
    delete framebuffer;
    delete renderPass;
    delete swapchain;
    delete device;
    

    // 🔽 Manually destroy surface if not handled in VulkanWindow
    if (instance && vulkanWindow->getSurface()) {
        vkDestroySurfaceKHR(instance->getInstance(), vulkanWindow->getSurface(), nullptr);
    }

    delete vulkanWindow;
    delete instance;

}
