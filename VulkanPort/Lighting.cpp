#include "Lighting.hpp"

#include <cmath>
#include <glm/geometric.hpp>
#include <numbers>

namespace painterly {
namespace {

// Three.js 0.66.2 hue interpolation for HSL with lightness fixed at 0.5.
double hueChannel(double low, double high, double hue) {
    if (hue < 0.0) hue += 1.0;
    if (hue > 1.0) hue -= 1.0;
    if (hue < 1.0 / 6.0) return low + (high - low) * 6.0 * hue;
    if (hue < 0.5) return high;
    if (hue < 2.0 / 3.0) return low + (high - low) * 6.0 * (2.0 / 3.0 - hue);
    return low;
}

glm::dvec3 keyLightColor(const LightSettings& light) {
    const double high = 0.5 * (1.0 + light.saturation);
    const double low = 1.0 - high;
    const double hue = light.hue;
    return {
        hueChannel(low, high, hue + 1.0 / 3.0),
        hueChannel(low, high, hue),
        hueChannel(low, high, hue - 1.0 / 3.0)};
}

DirectionalLight resolveKeyLight(const LightSettings& light, glm::dvec3 color) {
    const double phi = light.latitudeDegrees * std::numbers::pi / 180.0 + std::numbers::pi / 2.0;
    const double theta = light.longitudeDegrees * std::numbers::pi / 180.0;
    // The CoffeeScript wrapper negates its light position, then stroke.vs.glsl
    // negates the normalized Three.js direction again.
    const auto direction = glm::normalize(glm::dvec3{
        std::cos(theta) * std::sin(phi), std::sin(theta) * std::sin(phi), std::cos(phi)});
    const double intensity = light.enabled ? light.luminance : 0.0;
    return {glm::vec3(direction), glm::vec3(color * intensity)};
}

SceneLighting resolveSceneLighting(const ParametersController& settings, bool referenceWhiteKeys) {
    // Effective shader directions, in Graphics.setupLights insertion order.
    constexpr std::array<glm::vec3, 6> fillDirections{{
        {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}};
    SceneLighting result{glm::vec3(settings.ambient), {}};
    for (std::size_t i = 0; i < fillDirections.size(); ++i) {
        result.directional[i] = {fillDirections[i], glm::vec3(0.01f)};
    }
    for (std::size_t i = 0; i < settings.lights.size(); ++i) {
        const auto& light = settings.lights[i];
        const auto color = referenceWhiteKeys ? glm::dvec3(1.0) : keyLightColor(light);
        result.directional[i + fillDirections.size()] = resolveKeyLight(light, color);
    }
    return result;
}

} // namespace

SceneLighting resolveLighting(const ParametersController& settings) {
    return resolveSceneLighting(settings, false);
}

SceneLighting resolveReferenceLighting(const ParametersController& settings) {
    return resolveSceneLighting(settings, true);
}

} // namespace painterly
