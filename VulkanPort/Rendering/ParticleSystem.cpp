#include "ParticleSystem.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace painterly {
namespace {

struct TriangleSample {
    std::uint32_t a;
    std::uint32_t b;
    std::uint32_t c;
    float area;
    glm::vec3 faceNormal;
};

std::vector<TriangleSample> makeTriangles(const MeshData& mesh, double& totalArea) {
    if (mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size() % 3 != 0) {
        throw std::invalid_argument("Particle system source must contain indexed triangles");
    }

    std::vector<TriangleSample> triangles;
    triangles.reserve(mesh.indices.size() / 3);
    totalArea = 0.0;
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        const auto a = mesh.indices[i];
        const auto b = mesh.indices[i + 1];
        const auto c = mesh.indices[i + 2];
        if (a >= mesh.vertices.size() || b >= mesh.vertices.size() || c >= mesh.vertices.size()) {
            throw std::invalid_argument("Particle system source index is out of range");
        }

        const glm::vec3 edge1 = mesh.vertices[b].position - mesh.vertices[a].position;
        const glm::vec3 edge2 = mesh.vertices[c].position - mesh.vertices[a].position;
        const glm::vec3 crossProduct = glm::cross(edge1, edge2);
        const float twiceArea = glm::length(crossProduct);
        if (!std::isfinite(twiceArea)) {
            throw std::invalid_argument("Particle system source has non-finite geometry");
        }
        if (twiceArea <= 1e-12f) continue;

        const float area = twiceArea * 0.5f;
        totalArea += area;
        triangles.push_back({a, b, c, area, crossProduct / twiceArea});
    }
    return triangles;
}

void validateRange(const std::array<float, 2>& range, const char* name) {
    if (!std::isfinite(range[0]) || !std::isfinite(range[1]) || range[0] > range[1]) {
        throw std::invalid_argument(std::string("Invalid particle color range: ") + name);
    }
}

glm::vec3 hslToRgb(float hue, float saturation, float luminance) {
    hue -= std::floor(hue);
    saturation = std::clamp(saturation, 0.0f, 1.0f);
    luminance = std::clamp(luminance, 0.0f, 1.0f);
    if (saturation == 0.0f) return glm::vec3(luminance);

    const float q = luminance < 0.5f
        ? luminance * (1.0f + saturation)
        : luminance + saturation - luminance * saturation;
    const float p = 2.0f * luminance - q;
    const auto channel = [p, q](float t) {
        if (t < 0.0f) t += 1.0f;
        if (t > 1.0f) t -= 1.0f;
        if (t < 1.0f / 6.0f) return p + (q - p) * 6.0f * t;
        if (t < 1.0f / 2.0f) return q;
        if (t < 2.0f / 3.0f) return p + (q - p) * (2.0f / 3.0f - t) * 6.0f;
        return p;
    };
    return {channel(hue + 1.0f / 3.0f), channel(hue), channel(hue - 1.0f / 3.0f)};
}

float randomBetween(std::mt19937& generator, const std::array<float, 2>& range) {
    if (range[0] == range[1]) return range[0];
    return std::uniform_real_distribution<float>(range[0], range[1])(generator);
}

StrokeParticle sampleParticle(const MeshData& mesh,
    const std::vector<TriangleSample>& triangles,
    const std::vector<double>& cumulativeAreas,
    double totalArea,
    const StrokeLayerSettings& settings,
    std::mt19937& generator) {
    const double areaChoice = std::uniform_real_distribution<double>(0.0, totalArea)(generator);
    auto selected = std::lower_bound(cumulativeAreas.begin(), cumulativeAreas.end(), areaChoice);
    if (selected == cumulativeAreas.end()) selected = std::prev(cumulativeAreas.end());
    const auto& triangle = triangles[static_cast<std::size_t>(selected - cumulativeAreas.begin())];

    // The square-root transform produces uniform barycentric samples over a triangle.
    const float rootU = std::sqrt(std::uniform_real_distribution<float>(0.0f, 1.0f)(generator));
    const float v = std::uniform_real_distribution<float>(0.0f, 1.0f)(generator);
    const float wa = 1.0f - rootU;
    const float wb = rootU * (1.0f - v);
    const float wc = rootU * v;
    const auto& a = mesh.vertices[triangle.a];
    const auto& b = mesh.vertices[triangle.b];
    const auto& c = mesh.vertices[triangle.c];

    glm::vec3 normal = a.normal * wa + b.normal * wb + c.normal * wc;
    const float normalLengthSquared = glm::dot(normal, normal);
    if (normalLengthSquared > 1e-20f && std::isfinite(normalLengthSquared)) {
        normal *= 1.0f / std::sqrt(normalLengthSquared);
    } else {
        normal = triangle.faceNormal;
    }

    return {
        a.position * wa + b.position * wb + c.position * wc,
        normal,
        hslToRgb(randomBetween(generator, settings.hue),
            randomBetween(generator, settings.saturation),
            randomBetween(generator, settings.luminance))
    };
}

} // namespace

ParticleSystem::ParticleSystem(const MeshData& sourceMesh,
    std::vector<StrokeLayerSettings> layerSettings,
    std::uint32_t randomSeed) {
    double totalArea = 0.0;
    const auto triangles = makeTriangles(sourceMesh, totalArea);
    std::vector<double> cumulativeAreas;
    cumulativeAreas.reserve(triangles.size());
    double runningArea = 0.0;
    for (const auto& triangle : triangles) {
        runningArea += triangle.area;
        cumulativeAreas.push_back(runningArea);
    }

    std::mt19937 generator(randomSeed);
    layers_.reserve(layerSettings.size());
    for (auto& settings : layerSettings) {
        if (settings.strokeCount < 0) {
            throw std::invalid_argument("Particle layer stroke count cannot be negative");
        }
        validateRange(settings.hue, "hue");
        validateRange(settings.saturation, "saturation");
        validateRange(settings.luminance, "luminance");
        if (settings.strokeCount > 0 && totalArea <= std::numeric_limits<double>::epsilon()) {
            throw std::invalid_argument("Cannot place particles on a mesh with zero surface area");
        }

        ParticleLayer layer;
        layer.settings = std::move(settings);
        layer.particles.reserve(static_cast<std::size_t>(layer.settings.strokeCount));
        for (int i = 0; i < layer.settings.strokeCount; ++i) {
            layer.particles.push_back(sampleParticle(sourceMesh, triangles, cumulativeAreas,
                totalArea, layer.settings, generator));
        }
        std::shuffle(layer.particles.begin(), layer.particles.end(), generator);
        layers_.push_back(std::move(layer));
    }
}

MeshData ParticleSystem::renderMeshData() const {
    MeshData result;
    std::size_t visibleParticleCount = 0;
    for (const auto& layer : layers_) {
        if (layer.settings.enabled) visibleParticleCount += layer.particles.size();
    }
    result.vertices.reserve(visibleParticleCount * 4);
    result.indices.reserve(visibleParticleCount * 6);

    for (const auto& layer : layers_) {
        if (!layer.settings.enabled || layer.particles.empty() || layer.settings.strokeSize <= 0.0f) continue;
        const float halfLength = layer.settings.strokeSize * 0.75f;
        const float halfWidth = layer.settings.strokeSize * 0.22f;
        for (const auto& particle : layer.particles) {
            const glm::vec3 normal = glm::normalize(particle.normal);
            const glm::vec3 reference = std::abs(normal.y) < 0.9f
                ? glm::vec3(0.0f, 1.0f, 0.0f)
                : glm::vec3(1.0f, 0.0f, 0.0f);
            const glm::vec3 tangent = glm::normalize(glm::cross(reference, normal));
            const glm::vec3 bitangent = glm::normalize(glm::cross(normal, tangent));
            const glm::vec3 longAxis = tangent * halfLength;
            const glm::vec3 shortAxis = bitangent * halfWidth;
            const std::uint32_t base = static_cast<std::uint32_t>(result.vertices.size());
            const auto appendVertex = [&](const glm::vec3& position) {
                result.vertices.push_back({position, particle.color, normal, glm::vec2(0.0f)});
            };
            appendVertex(particle.position - longAxis - shortAxis);
            appendVertex(particle.position + longAxis - shortAxis);
            appendVertex(particle.position + longAxis + shortAxis);
            appendVertex(particle.position - longAxis + shortAxis);
            result.indices.insert(result.indices.end(), {
                base, base + 1, base + 2, base, base + 2, base + 3
            });
        }
    }
    return result;
}

} // namespace painterly
