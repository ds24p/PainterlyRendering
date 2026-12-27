#pragma once

#include "Lighting.hpp"

#include <cstddef>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace painterly {

// Matches the vertex shader's constant-buffer layout.
struct alignas(16) PreviewUniforms {
    struct Directional {
        glm::vec4 directionToLight;
        glm::vec4 weightedColor;
    };

    glm::mat4 model;
    glm::mat4 view;
    glm::mat4 projection;
    glm::vec4 ambient;
    std::array<Directional, std::tuple_size_v<decltype(SceneLighting::directional)>> directional;
    glm::vec4 cameraPosition;
    glm::vec4 specular;
};

static_assert(sizeof(PreviewUniforms::Directional) == 32);
static_assert(offsetof(PreviewUniforms::Directional, weightedColor) == 16);
static_assert(offsetof(PreviewUniforms, view) == 64);
static_assert(offsetof(PreviewUniforms, projection) == 128);
static_assert(offsetof(PreviewUniforms, ambient) == 192);
static_assert(offsetof(PreviewUniforms, directional) == 208);
static_assert(offsetof(PreviewUniforms, cameraPosition) == 496);
static_assert(offsetof(PreviewUniforms, specular) == 512);
static_assert(sizeof(PreviewUniforms) == 528);

inline PreviewUniforms makePreviewUniforms(const glm::mat4& model, const glm::mat4& view,
    const glm::mat4& projection, glm::vec3 cameraPosition, const ParametersController& settings) {
    const auto lighting = resolveLighting(settings);
    const auto& layer = settings.layers.front();
    PreviewUniforms uniforms{model, view, projection, glm::vec4(lighting.ambient, 0.0f), {},
        glm::vec4(cameraPosition, 0.0f), {layer.specularIntensity, layer.specularPower, 0.0f, 0.0f}};
    for (std::size_t i = 0; i < lighting.directional.size(); ++i) {
        const auto& light = lighting.directional[i];
        uniforms.directional[i] = {glm::vec4(light.directionToLight, 0.0f), glm::vec4(light.weightedColor, 0.0f)};
    }
    return uniforms;
}

} // namespace painterly
