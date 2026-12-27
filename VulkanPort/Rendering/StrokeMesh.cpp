#include "StrokeMesh.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>

namespace painterly {
namespace {

MeshData expandedGeometry(const MeshData& source, float amount) {
    if (!std::isfinite(amount)) {
        throw std::invalid_argument("Stroke mesh expansion must be finite");
    }
    if (source.vertices.empty() || source.indices.empty() || source.indices.size() % 3 != 0) {
        throw std::invalid_argument("Stroke mesh source must contain indexed triangles");
    }

    MeshData expanded = source;
    std::vector<glm::vec3> normalSums(source.vertices.size(), glm::vec3(0.0f));
    for (std::size_t i = 0; i < source.indices.size(); i += 3) {
        const auto ia = source.indices[i];
        const auto ib = source.indices[i + 1];
        const auto ic = source.indices[i + 2];
        if (ia >= source.vertices.size() || ib >= source.vertices.size() || ic >= source.vertices.size()) {
            throw std::invalid_argument("Stroke mesh source index is out of range");
        }
        const glm::vec3 a = source.vertices[ia].position;
        const glm::vec3 b = source.vertices[ib].position;
        const glm::vec3 c = source.vertices[ic].position;
        const glm::vec3 faceNormal = glm::cross(b - a, c - a);
        if (glm::dot(faceNormal, faceNormal) > 1e-20f) {
            normalSums[ia] += faceNormal;
            normalSums[ib] += faceNormal;
            normalSums[ic] += faceNormal;
        }
    }

    for (std::size_t i = 0; i < expanded.vertices.size(); ++i) {
        const float lengthSquared = glm::dot(normalSums[i], normalSums[i]);
        if (lengthSquared > 1e-20f) {
            const glm::vec3 normal = normalSums[i] / std::sqrt(lengthSquared);
            expanded.vertices[i].position += normal * amount;
            expanded.vertices[i].normal = normal;
        }
    }
    return expanded;
}

} // namespace

StrokeMesh::StrokeMesh(VkDevice device,
    VkPhysicalDevice physicalDevice,
    const MeshData& originalGeometry,
    float borderSize,
    const std::vector<MeshData>& strokeLayerGeometry) {
    const MeshData depthGeometry = expandedGeometry(originalGeometry, 0.1f);
    const MeshData outlineGeometry = expandedGeometry(originalGeometry, borderSize);
    depthMesh_ = std::make_unique<Mesh>(device, physicalDevice,
        depthGeometry.vertices, depthGeometry.indices, depthGeometry.hasUVs);
    outlineMesh_ = std::make_unique<Mesh>(device, physicalDevice,
        outlineGeometry.vertices, outlineGeometry.indices, outlineGeometry.hasUVs);

    strokeLayerMeshes_.reserve(strokeLayerGeometry.size());
    for (const auto& layer : strokeLayerGeometry) {
        strokeLayerMeshes_.push_back(std::make_unique<Mesh>(device, physicalDevice,
            layer.vertices, layer.indices, layer.hasUVs));
    }
}

} // namespace painterly
