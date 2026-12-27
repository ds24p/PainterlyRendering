#include "VulkanCommand.hpp"
#include <backends/imgui_impl_vulkan.h>
#include <imgui.h>
#include <stdexcept>

VulkanCommand::VulkanCommand(VkDevice device,
    uint32_t queueFamilyIndex,
    VkRenderPass renderPass,
    VkExtent2D extent,
    const std::vector<VkFramebuffer>& framebuffers,
    VkPipeline pipeline)
    : device(device),
    renderPass(renderPass),
    extent(extent),
    framebuffers(framebuffers),
    pipeline(pipeline) {

    createCommandPool(queueFamilyIndex);
    allocateCommandBuffers(framebuffers.size());
}

VulkanCommand::~VulkanCommand() {
    vkDestroyCommandPool(device, commandPool, nullptr);
}

void VulkanCommand::createCommandPool(uint32_t queueFamilyIndex) {
    VkCommandPoolCreateInfo poolInfo{};
    poolInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    poolInfo.queueFamilyIndex = queueFamilyIndex;
    poolInfo.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;

    if (vkCreateCommandPool(device, &poolInfo, nullptr, &commandPool) != VK_SUCCESS) {
        throw std::runtime_error("Failed to create command pool!");
    }
}

void VulkanCommand::allocateCommandBuffers(size_t count) {
    commandBuffers.resize(count);

    VkCommandBufferAllocateInfo allocInfo{};
    allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocInfo.commandPool = commandPool;
    allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    allocInfo.commandBufferCount = static_cast<uint32_t>(count);

    if (vkAllocateCommandBuffers(device, &allocInfo, commandBuffers.data()) != VK_SUCCESS) {
        throw std::runtime_error("Failed to allocate command buffers!");
    }
}

VkCommandBuffer VulkanCommand::getCommandBuffer(uint32_t index) const {
    return commandBuffers.at(index);
}

void VulkanCommand::recordCommandBuffer(
    uint32_t imageIndex,
    Mesh& sourceMesh,
    Mesh& renderMesh,
    bool usesParticleMesh,
    CameraPositionTarget& positionTarget,
    VkPipeline positionPipeline,
    VkPipelineLayout positionLayout,
    VkPipeline opaquePipeline,
    VkPipelineLayout opaqueLayout,
    VkPipeline strokePipeline,
    VkPipelineLayout strokeLayout,
    VkDescriptorSet descriptorSet)
{
    VkCommandBuffer cmd = commandBuffers[imageIndex];
    if (vkResetCommandBuffer(cmd, 0) != VK_SUCCESS) {
        throw std::runtime_error("Failed to reset command buffer!");
    }

    // --- Begin command buffer recording ---
    VkCommandBufferBeginInfo beginInfo{};
    beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    beginInfo.flags = 0;
    beginInfo.pInheritanceInfo = nullptr;

    if (vkBeginCommandBuffer(cmd, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("Failed to begin recording command buffer!");
    }

    VkClearValue positionClearValues[2]{};
    positionClearValues[0].color = {{0.0f, 0.0f, 0.0f, 0.0f}};
    positionClearValues[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo positionPassInfo{};
    positionPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    positionPassInfo.renderPass = positionTarget.renderPass();
    positionPassInfo.framebuffer = positionTarget.framebuffer();
    positionPassInfo.renderArea.extent = positionTarget.extent();
    positionPassInfo.clearValueCount = 2;
    positionPassInfo.pClearValues = positionClearValues;
    vkCmdBeginRenderPass(cmd, &positionPassInfo, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, positionPipeline);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, positionLayout,
        0, 1, &descriptorSet, 0, nullptr);
    sourceMesh.bind(cmd);
    sourceMesh.draw(cmd);
    vkCmdEndRenderPass(cmd);

    // --- Begin final color render pass ---
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass;
    renderPassInfo.framebuffer = framebuffers[imageIndex];
    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent = extent;

    VkClearValue clearValues[2]{};
    clearValues[0].color = { { 0.1f, 0.1f, 0.1f, 1.0f } };
    clearValues[1].depthStencil = { 1.0f, 0 };
    renderPassInfo.clearValueCount = 2;
    renderPassInfo.pClearValues = clearValues;

    vkCmdBeginRenderPass(cmd, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    // --- Bind the graphics pipeline ---
    const auto selectedPipeline = usesParticleMesh ? strokePipeline : opaquePipeline;
    const auto selectedLayout = usesParticleMesh ? strokeLayout : opaqueLayout;
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, selectedPipeline);

    // --- Bind the descriptor set (for uniforms like MVP matrices) ---
    vkCmdBindDescriptorSets(
        cmd,
        VK_PIPELINE_BIND_POINT_GRAPHICS,
        selectedLayout,
        0,                  // firstSet
        1,                  // descriptorSetCount
        &descriptorSet,
        0, nullptr          // dynamic offset count & values
    );

    // --- Bind mesh buffers (vertex + index) and issue draw command ---
    renderMesh.bind(cmd);
    renderMesh.draw(cmd);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);

    // --- End render pass and command buffer ---
    vkCmdEndRenderPass(cmd);

    if (vkEndCommandBuffer(cmd) != VK_SUCCESS) {
        throw std::runtime_error("Failed to record command buffer!");
    }
}
