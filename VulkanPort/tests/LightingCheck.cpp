#include "Lighting.hpp"
#include "PreviewUniforms.hpp"
#include "VulkanBuffer.hpp"

#include <catch2/catch_test_macros.hpp>
#include <glm/geometric.hpp>
#include <vulkan/vulkan_raii.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

namespace {

using namespace painterly;
using Vec4 = std::array<float, 4>;
using Sample = std::array<Vec4, 24>;
using Result = std::array<Vec4, 3>;
static_assert(sizeof(Vec4) == 16);
constexpr float shaderTolerance = 3e-5f;

Vec4 pack(glm::vec3 value) {
    return {value.x, value.y, value.z, 0.0f};
}

void checkValue(float actual, float expected, const char* name) {
    INFO(name);
    CAPTURE(actual, expected);
    REQUIRE(std::abs(actual - expected) <= shaderTolerance);
}

Sample makeSample(const SceneLighting& lights, glm::vec3 camera, glm::vec3 position,
    glm::vec3 normal, glm::vec3 color, const StrokeLayerSettings& layer) {
    Sample sample{pack(lights.ambient), pack(camera), pack(position), pack(normal), pack(color),
        {layer.specularIntensity, layer.specularPower, 0.0f, 0.0f}};
    for (std::size_t i = 0; i < lights.directional.size(); ++i) {
        sample[6 + 2 * i] = pack(lights.directional[i].directionToLight);
        sample[7 + 2 * i] = pack(lights.directional[i].weightedColor);
    }
    return sample;
}

glm::vec3 readVec(std::istream& input) {
    glm::vec3 value{};
    REQUIRE(static_cast<bool>(input >> value.x >> value.y >> value.z));
    return value;
}

void addSphereSamples(std::vector<Sample>& samples, const char* fixturePath) {
    std::ifstream input(fixturePath);
    ParametersController reference;
    input >> reference.ambient;
    for (auto& light : reference.lights) {
        input >> light.latitudeDegrees >> light.longitudeDegrees >> light.luminance;
    }
    const auto camera = readVec(input);
    auto& layer = reference.layers.front();
    int count = 0;
    input >> layer.specularIntensity >> layer.specularPower >> count;
    REQUIRE(bool(input));
    REQUIRE(count == 500);
    const auto lights = resolveReferenceLighting(reference);
    REQUIRE(lights.ambient == glm::vec3(0.0f));
    const auto interactiveLights = resolveLighting(ParametersController{});
    for (std::size_t i = 0; i < lights.directional.size(); ++i) {
        const auto& light = lights.directional[i];
        REQUIRE(light.directionToLight == interactiveLights.directional[i].directionToLight);
        REQUIRE(light.weightedColor == glm::vec3(i < 6 ? 0.01f : 2.0f));
    }
    for (int i = 0; i < count; ++i) {
        const auto position = readVec(input);
        const auto normal = readVec(input);
        const auto color = readVec(input);
        samples.push_back(makeSample(lights, camera, position, normal, color, layer));
    }
}

std::vector<uint32_t> readSpirv(const char* path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    REQUIRE((size > 0 && size % 4 == 0));
    std::vector<uint32_t> words(static_cast<std::size_t>(size) / 4);
    input.seekg(0);
    REQUIRE(static_cast<bool>(input.read(reinterpret_cast<char*>(words.data()), size)));
    return words;
}

std::vector<Result> runShader(const char* path, const std::vector<Sample>& samples,
    const vk::raii::PhysicalDevice& physical, uint32_t family) {
    const float priority = 1.0f;
    const vk::DeviceQueueCreateInfo queueInfo({}, family, 1, &priority);
    const vk::raii::Device device(physical, vk::DeviceCreateInfo({}, queueInfo));
    const auto queue = device.getQueue(family, 0);

    constexpr auto storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    constexpr auto host = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
    const auto inputSize = samples.size() * sizeof(Sample);
    const auto outputSize = samples.size() * sizeof(Result);
    VulkanBuffer input(*device, *physical, inputSize, storage, host);
    VulkanBuffer output(*device, *physical, outputSize, storage, host);
    input.copyData(samples.data(), inputSize);

    constexpr auto storageType = vk::DescriptorType::eStorageBuffer;
    constexpr auto compute = vk::ShaderStageFlagBits::eCompute;
    const std::array bindings{
        vk::DescriptorSetLayoutBinding(0, storageType, 1, compute),
        vk::DescriptorSetLayoutBinding(1, storageType, 1, compute)};
    const auto layout = device.createDescriptorSetLayout(vk::DescriptorSetLayoutCreateInfo({}, bindings));
    const auto pipelineLayout = device.createPipelineLayout(vk::PipelineLayoutCreateInfo({}, *layout));
    const vk::DescriptorPoolSize poolSize(storageType, 2);
    const auto pool = device.createDescriptorPool(vk::DescriptorPoolCreateInfo(
        vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet, 1, poolSize));
    const auto sets = device.allocateDescriptorSets(vk::DescriptorSetAllocateInfo(*pool, *layout));
    const vk::DescriptorBufferInfo inputInfo(input.getBuffer(), 0, inputSize);
    const vk::DescriptorBufferInfo outputInfo(output.getBuffer(), 0, outputSize);
    const std::array writes{
        vk::WriteDescriptorSet(*sets.front(), 0, 0, 1, storageType, nullptr, &inputInfo),
        vk::WriteDescriptorSet(*sets.front(), 1, 0, 1, storageType, nullptr, &outputInfo)};
    device.updateDescriptorSets(writes, {});

    const auto words = readSpirv(path);
    const auto shader = device.createShaderModule(vk::ShaderModuleCreateInfo({}, words));
    const vk::PipelineShaderStageCreateInfo stage({}, compute, *shader, "main");
    const auto pipeline = device.createComputePipeline(nullptr, vk::ComputePipelineCreateInfo({}, stage, *pipelineLayout));
    const auto commands = device.createCommandPool(vk::CommandPoolCreateInfo({}, family));
    const auto buffers = device.allocateCommandBuffers(
        vk::CommandBufferAllocateInfo(*commands, vk::CommandBufferLevel::ePrimary, 1));
    const auto& command = buffers.front();
    command.begin(vk::CommandBufferBeginInfo(vk::CommandBufferUsageFlagBits::eOneTimeSubmit));
    command.bindPipeline(vk::PipelineBindPoint::eCompute, *pipeline);
    command.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *pipelineLayout, 0, *sets.front(), {});
    command.dispatch(static_cast<uint32_t>(samples.size()), 1, 1);
    const vk::MemoryBarrier barrier(vk::AccessFlagBits::eShaderWrite, vk::AccessFlagBits::eHostRead);
    command.pipelineBarrier(vk::PipelineStageFlagBits::eComputeShader, vk::PipelineStageFlagBits::eHost,
        {}, barrier, {}, {});
    command.end();
    const auto fence = device.createFence(vk::FenceCreateInfo{});
    vk::SubmitInfo submit;
    submit.setCommandBuffers(*command);
    queue.submit(submit, *fence);
    REQUIRE(device.waitForFences(*fence, true, UINT64_MAX) == vk::Result::eSuccess);

    std::vector<Result> results(samples.size());
    void* mapped = nullptr;
    REQUIRE(vkMapMemory(*device, output.getMemory(), 0, outputSize, 0, &mapped) == VK_SUCCESS);
    std::memcpy(results.data(), mapped, outputSize);
    vkUnmapMemory(*device, output.getMemory());
    return results;
}

} // namespace

TEST_CASE("preview uniforms pack the current lighting settings", "[lighting]") {
    ParametersController settings;
    settings.ambient = 0.125f;
    settings.lights.front() = {0, 0, 0, 1, 2, true};
    settings.layers.front().specularIntensity = 0.75f;
    settings.layers.front().specularPower = 12.0f;
    const glm::mat4 model(1.0f), view(2.0f), projection(3.0f);
    const auto uniforms = makePreviewUniforms(model, view, projection, {-0.45f, 0.0f, 3.0f}, settings);
    REQUIRE(uniforms.model == model);
    REQUIRE(uniforms.view == view);
    REQUIRE(uniforms.projection == projection);
    REQUIRE(uniforms.ambient == glm::vec4(0.125f, 0.125f, 0.125f, 0.0f));
    REQUIRE(uniforms.cameraPosition == glm::vec4(-0.45f, 0.0f, 3.0f, 0.0f));
    REQUIRE(uniforms.specular == glm::vec4(0.75f, 12.0f, 0.0f, 0.0f));
    REQUIRE(glm::length(uniforms.directional[6].directionToLight - glm::vec4(1, 0, 0, 0)) < 1e-6f);
    REQUIRE(uniforms.directional[6].weightedColor == glm::vec4(2, 0, 0, 0));
}

TEST_CASE("lighting matches original GLSL on Vulkan", "[lighting]") {
    ParametersController settings;
    const auto defaults = resolveLighting(settings);
    REQUIRE(defaults.ambient == glm::vec3(0.2f));
    const std::array<glm::vec3, 6> axes{{
        {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
    for (std::size_t i = 0; i < axes.size(); ++i) {
        REQUIRE((defaults.directional[i].directionToLight == axes[i] &&
            defaults.directional[i].weightedColor == glm::vec3(0.01f)));
    }
    // From ReferenceScene.addLight's latitude/longitude conversion followed
    // by the original stroke shader's direction negation.
    const std::array<glm::vec3, 3> keyDirections{{
        {0.8660254f, 0, 0.5f},
        {-0.33454618f, -0.9191581f, 0.20791169f},
        {-0.27165377f, 0.5825634f, 0.76604444f}}};
    for (std::size_t i = 0; i < keyDirections.size(); ++i) {
        const auto& key = defaults.directional[axes.size() + i];
        REQUIRE((glm::length(key.directionToLight - keyDirections[i]) < 1e-6f &&
            key.weightedColor == glm::vec3(1)));
    }
    std::vector<Sample> samples;
    const auto& layer = settings.layers.front();
    const glm::vec3 origin(0);
    samples.push_back(makeSample(defaults, {0, 0, 2}, origin, {1, 2, 1}, {0.4f, 0.3f, 0.2f}, layer));
    settings.lights[0] = LightSettings{0, 0, 0, 1, 2, true};
    settings.lights[1].enabled = false;
    auto lights = resolveLighting(settings);
    REQUIRE((glm::length(lights.directional[6].directionToLight - glm::vec3(1, 0, 0)) < 1e-6f &&
        lights.directional[6].weightedColor == glm::vec3(2, 0, 0) &&
        lights.directional[7].weightedColor == glm::vec3(0)));
    settings.lights[2] = LightSettings{0, 0, 0.25f, 0.5f, 2, true};
    // Three.js Color.setHSL(0.25, 0.5, 0.5), multiplied by intensity 2.
    REQUIRE(glm::length(resolveLighting(settings).directional[8].weightedColor -
        glm::vec3(1.0f, 1.5f, 0.5f)) < 1e-6f);
    for (auto& light : lights.directional) light.weightedColor = glm::vec3(0);
    samples.push_back(makeSample(lights, {0, 0, 2}, origin, {0, 0, 1}, {0.5f, 0.25f, 1}, layer));
    lights.ambient = glm::vec3(0);
    lights.directional[6].weightedColor = glm::vec3(2, 0, 0);
    samples.push_back(makeSample(lights, {1, 0, 0}, origin, {1, 0, 0}, {0.5f, 1, 1}, layer));
    samples.push_back(makeSample(lights, {-1, 0, 0}, origin, {0, 0, 1}, {0.5f, 1, 1}, layer));
    samples.push_back(makeSample(lights, {1, 0, 0}, origin, {0, 0, 1}, {0.5f, 1, 1}, layer));

    // The red light reflects toward -X. This camera gives a reflection dot of 3/5.
    const auto addOffAxisSample = [&](const StrokeLayerSettings& specular) {
        const auto index = samples.size();
        samples.push_back(makeSample(lights, {-3, 4, 0}, origin, {0, 0, 1}, {0.5f, 1, 1}, specular));
        return index;
    };
    const auto offAxisDefault = addOffAxisSample(layer);
    auto dimmerSpecular = layer;
    dimmerSpecular.specularIntensity = 0.75f;
    const auto offAxisDimmer = addOffAxisSample(dimmerSpecular);
    auto broaderSpecular = layer;
    broaderSpecular.specularPower = 2.0f;
    const auto offAxisBroader = addOffAxisSample(broaderSpecular);
    addSphereSamples(samples, LIGHTING_FIXTURE);
    REQUIRE(samples.size() == 508);

    const vk::raii::Context context;
    vk::ApplicationInfo app;
    app.apiVersion = VK_API_VERSION_1_2;
    vk::InstanceCreateInfo instanceInfo;
    instanceInfo.pApplicationInfo = &app;
    const auto instance = context.createInstance(instanceInfo);
    for (const auto& physical : instance.enumeratePhysicalDevices()) {
        if (physical.getProperties().apiVersion < VK_API_VERSION_1_2) continue;
        const auto families = physical.getQueueFamilyProperties();
        for (uint32_t family = 0; family < families.size(); ++family) {
            if (!(families[family].queueFlags & vk::QueueFlagBits::eCompute)) continue;
            const auto actual = runShader(LIGHTING_SLANG_SPIRV, samples, physical, family);
            const auto reference = runShader(LIGHTING_REFERENCE_SPIRV, samples, physical, family);
            float maxError = 0;
            for (std::size_t i = 0; i < samples.size(); ++i) {
                for (std::size_t row = 0; row < 3; ++row) {
                    for (std::size_t channel = 0; channel < 4; ++channel) {
                        const float error = std::abs(actual[i][row][channel] - reference[i][row][channel]);
                        CAPTURE(i, row, channel, actual[i][row][channel], reference[i][row][channel]);
                        REQUIRE(error <= shaderTolerance);
                        maxError = std::max(maxError, error);
                    }
                }
            }
            checkValue(actual[1][2][0], 0.1f, "Ambient-only tinted red");
            checkValue(actual[2][0][0], 2.0f, "Front-facing red diffuse");
            checkValue(actual[2][1][0], 4.0f, "Front-facing red specular");
            checkValue(actual[3][0][0], 0.0f, "Grazing red diffuse");
            checkValue(actual[3][1][0], 4.0f, "Grazing red specular");
            checkValue(actual[4][1][0], 0.0f, "Red specular after moving camera");
            // Red specular is light red (2) times intensity times (3/5)^power.
            checkValue(actual[offAxisDefault][1][0], 0.5184f, "Off-axis specular with defaults");
            checkValue(actual[offAxisDimmer][1][0], 0.1944f, "Off-axis specular with reduced intensity");
            checkValue(actual[offAxisBroader][1][0], 1.44f, "Off-axis specular with reduced power");
            std::cout << physical.getProperties().deviceName.data() << ": " << samples.size()
                << " lighting samples, maximum absolute error " << maxError << '\n';
            return;
        }
    }
    FAIL("No Vulkan 1.2 compute device available");
}
