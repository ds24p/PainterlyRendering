#pragma once

#include "Settings/ParametersController.hpp"

#include <array>
#include <glm/vec3.hpp>
#include <tuple>

namespace painterly {

struct DirectionalLight {
    glm::vec3 directionToLight;
    glm::vec3 weightedColor;
};

struct SceneLighting {
    glm::vec3 ambient;
    std::array<DirectionalLight, 6 + std::tuple_size_v<decltype(ParametersController::lights)>> directional;
};

SceneLighting resolveLighting(const ParametersController& settings);
// The deterministic scene uses Graphics.addLight with literal white keys.
SceneLighting resolveReferenceLighting(const ParametersController& settings);

} // namespace painterly
