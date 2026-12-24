#pragma once

#include "External/VkTemplate/Camera.hpp"
#include "External/VkTemplate/Mesh.hpp"
#include "External/VkTemplate/Timer.hpp"

#include <filesystem>
#include <functional>
#include <optional>

class GameObject {
public:
    explicit GameObject(std::optional<std::filesystem::path> path = std::nullopt);
    void load(VkDevice device, VkPhysicalDevice physicalDevice);
    Mesh& mesh() const { return *gpuMesh; }
    const glm::mat4& framing() const { return previewTransform; }
    bool isObj() const { return path.has_value(); }

private:
    std::optional<std::filesystem::path> path;
    std::unique_ptr<Mesh> gpuMesh;
    glm::mat4 previewTransform{1.0f};
};

class Scene {
public:
    Scene(float aspect, GameObject& initialObject);
    void activate(GameObject& object);
    Mesh& mesh() const { return activeObject.get().mesh(); }
    Camera& camera() { return previewCamera; }
    glm::mat4 modelMatrix() const;

private:
    std::reference_wrapper<GameObject> activeObject;
    Camera previewCamera;
    Timer timer;
};
