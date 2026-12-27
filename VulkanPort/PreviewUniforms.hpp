#pragma once

#include "Lighting.hpp"

#include <cstddef>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace painterly {

using glm::mat4;
using glm::vec2;
using glm::vec3;
using glm::vec4;

// Matches the vertex shader's constant-buffer layout.
struct alignas(16) PreviewUniforms {
    struct Directional {
        vec4 directionToLight;
        vec4 weightedColor;
    };

    mat4 model;
    mat4 view;
    mat4 projection;
    vec4 ambient;
    std::array<Directional, std::tuple_size_v<decltype(SceneLighting::directional)>> directional;
    vec4 cameraPosition;
    vec4 specular;
    vec4 renderSettings;
    vec4 cameraRight;
    vec4 cameraUp;
};

static_assert(sizeof(PreviewUniforms::Directional) == 32);
static_assert(offsetof(PreviewUniforms::Directional, weightedColor) == 16);
static_assert(offsetof(PreviewUniforms, view) == 64);
static_assert(offsetof(PreviewUniforms, projection) == 128);
static_assert(offsetof(PreviewUniforms, ambient) == 192);
static_assert(offsetof(PreviewUniforms, directional) == 208);
static_assert(offsetof(PreviewUniforms, cameraPosition) == 496);
static_assert(offsetof(PreviewUniforms, specular) == 512);
static_assert(offsetof(PreviewUniforms, renderSettings) == 528);
static_assert(offsetof(PreviewUniforms, cameraRight) == 544);
static_assert(offsetof(PreviewUniforms, cameraUp) == 560);
static_assert(sizeof(PreviewUniforms) == 576);

inline PreviewUniforms makePreviewUniforms(const mat4& model, const mat4& view,
    const mat4& projection, vec3 cameraPosition, const ParametersController& settings,
    bool useBrushTexture = false, vec2 viewportSize = vec2(1.0f)) {
    const auto lighting = resolveLighting(settings);
    const auto& layer = settings.layers.front();
    const mat4 inverseView = glm::inverse(view);
    PreviewUniforms uniforms{model, view, projection, vec4(lighting.ambient, 0.0f), {},
        vec4(cameraPosition, 0.0f), {layer.specularIntensity, layer.specularPower,
            useBrushTexture ? 1.0f : 0.0f, 0.0f},
        vec4(viewportSize, 0.0f, 0.0f),
        vec4(vec3(inverseView[0]), 0.0f), vec4(vec3(inverseView[1]), 0.0f)};
    for (std::size_t i = 0; i < lighting.directional.size(); ++i) {
        const auto& light = lighting.directional[i];
        uniforms.directional[i] = {vec4(light.directionToLight, 0.0f), vec4(light.weightedColor, 0.0f)};
    }
    return uniforms;
}

} // namespace painterly
