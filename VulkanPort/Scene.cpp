#include "Scene.hpp"

#include "External/VkTemplate/CubeMesh.hpp"
#include "External/VkTemplate/ObjPreview.hpp"

#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
#include <utility>

namespace {

bool sameParticleSettings(const painterly::StrokeLayerSettings& left,
    const painterly::StrokeLayerSettings& right) {
    return left.enabled == right.enabled && left.strokeCount == right.strokeCount &&
        left.strokeSize == right.strokeSize && left.strokeTexture == right.strokeTexture &&
        left.curveFactor == right.curveFactor && left.enableRotation == right.enableRotation &&
        left.hue == right.hue &&
        left.saturation == right.saturation && left.luminance == right.luminance;
}

} // namespace

GameObject::GameObject(std::optional<std::filesystem::path> path) : path(std::move(path)) {}

void GameObject::load(VkDevice device, VkPhysicalDevice physicalDevice) {
    if (gpuMesh) return;
    if (!path) {
        gpuMesh = std::make_unique<CubeMesh>(device, physicalDevice);
        sourceMeshData = CubeMesh::data();
        return;
    }

    const auto data = loadObjPreview(*path);
    sourceMeshData = data;
    auto candidate = std::make_unique<Mesh>(device, physicalDevice,
        data.vertices, data.indices, data.hasUVs);
    glm::dvec3 minimum(data.vertices.front().position);
    glm::dvec3 maximum = minimum;
    for (const auto& vertex : data.vertices) {
        minimum = glm::min(minimum, glm::dvec3(vertex.position));
        maximum = glm::max(maximum, glm::dvec3(vertex.position));
    }
    const glm::dvec3 center = (minimum + maximum) * 0.5;
    const double scale = 0.9 / std::max(glm::length(maximum - center), 1e-6);
    const auto framing = glm::translate(glm::dmat4(1.0), -center * scale);
    previewTransform = glm::mat4(glm::scale(framing, glm::dvec3(scale)));
    gpuMesh = std::move(candidate);
}

bool GameObject::particleSettingsChanged(
    const std::vector<painterly::StrokeLayerSettings>& settings) const {
    if (!hasParticleSettings || particleSettings.size() != settings.size()) return true;
    for (std::size_t i = 0; i < settings.size(); ++i) {
        if (!sameParticleSettings(particleSettings[i], settings[i])) return true;
    }
    return false;
}

void GameObject::updateParticles(VkDevice device,
    VkPhysicalDevice physicalDevice,
    const std::vector<painterly::StrokeLayerSettings>& settings,
    std::uint32_t randomSeed) {
    if (!gpuMesh) throw std::logic_error("Load the scene object before generating particles");
    auto candidateSystem = std::make_unique<painterly::ParticleSystem>(sourceMeshData, settings, randomSeed);
    auto renderData = candidateSystem->renderMeshData();
    std::unique_ptr<Mesh> candidateMesh;
    if (!renderData.vertices.empty()) {
        candidateMesh = std::make_unique<Mesh>(device, physicalDevice,
            renderData.vertices, renderData.indices, renderData.hasUVs);
    }
    particleSystem = std::move(candidateSystem);
    particleMesh = std::move(candidateMesh);
    particleSettings = settings;
    hasParticleSettings = true;
}

Scene::Scene(float aspect, GameObject& initialObject)
    : activeObject(initialObject), previewCamera(45.0f, aspect, 0.1f, 100.0f) {
    activate(initialObject);
}

void Scene::activate(GameObject& object) {
    activeObject = object;
    const float horizontalOffset = object.isObj() ? -0.45f : 0.0f;
    previewCamera.setPosition({horizontalOffset, 0.0f, 3.0f});
    previewCamera.setTarget({horizontalOffset, 0.0f, 0.0f});
}

glm::mat4 Scene::modelMatrix() const {
    const float angle = glm::radians(timer.getTimeSinceStart() * 45.0f);
    return glm::rotate(glm::mat4(1.0f), angle, glm::vec3(0.0f, 1.0f, 0.0f))
        * activeObject.get().framing();
}
