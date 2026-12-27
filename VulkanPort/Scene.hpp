#pragma once

#include "External/VkTemplate/Camera.hpp"
#include "External/VkTemplate/Mesh.hpp"
#include "External/VkTemplate/Timer.hpp"

#include <filesystem>
#include <functional>
#include <optional>

using std::optional;
using glm::mat4;

class GameObject {
public:
    explicit GameObject(optional<std::filesystem::path> path = std::nullopt);
    void load(VkDevice device, VkPhysicalDevice physicalDevice);
    Mesh& mesh() const { return *gpuMesh; }
    const mat4& framing() const { return previewTransform; }
    bool isObj() const { return path.has_value(); }

private:
    optional<std::filesystem::path> path;
    std::unique_ptr<Mesh> gpuMesh;
    mat4 previewTransform{1.0f};
};

class Scene {
public:
    Scene(float aspect, GameObject& initialObject);
    void activate(GameObject& object);
    Mesh& mesh() const { return activeObject.get().mesh(); }
    Camera& camera() { return previewCamera; }
    mat4 modelMatrix() const;

private:
    std::reference_wrapper<GameObject> activeObject;
    Camera previewCamera;
    Timer timer;
};
