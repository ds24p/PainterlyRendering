#include "Scene.hpp"

#include "../External/VkTemplate/CubeMesh.hpp"
#include "../External/VkTemplate/ObjPreview.hpp"

#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>
#include <utility>

using std::make_unique;
using std::move;

GameObject::GameObject(optional<path> path) : modelPath(move(path)) {}

void GameObject::load(VkDevice device, VkPhysicalDevice physicalDevice) {
    if (gpuMesh) return;
    if (!modelPath) {
        gpuMesh = make_unique<CubeMesh>(device, physicalDevice);
        return;
    }

    const auto data = loadObjPreview(*modelPath);
    auto candidate = make_unique<Mesh>(device, physicalDevice,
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
