#pragma once

#include "External/VkTemplate/Camera.hpp"
#include "External/VkTemplate/Mesh.hpp"
#include "External/VkTemplate/Timer.hpp"
#include "Rendering/ParticleSystem.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <cstdint>
#include <vector>

using std::optional;
using glm::mat4;

class GameObject {
public:
    explicit GameObject(optional<std::filesystem::path> path = std::nullopt);
    void load(VkDevice device, VkPhysicalDevice physicalDevice);
    void updateParticles(VkDevice device, VkPhysicalDevice physicalDevice,
        const std::vector<painterly::StrokeLayerSettings>& settings, std::uint32_t randomSeed);
    bool particleSettingsChanged(const std::vector<painterly::StrokeLayerSettings>& settings) const;
    Mesh& mesh() const { return *gpuMesh; }
    Mesh& renderMesh() const { return particleMesh ? *particleMesh : *gpuMesh; }
    bool usesParticleMesh() const { return particleMesh != nullptr; }
    const mat4& framing() const { return previewTransform; }
    bool isObj() const { return path.has_value(); }

private:
    optional<std::filesystem::path> path;
    std::unique_ptr<Mesh> gpuMesh;
    MeshData sourceMeshData;
    std::unique_ptr<painterly::ParticleSystem> particleSystem;
    std::unique_ptr<Mesh> particleMesh;
    std::vector<painterly::StrokeLayerSettings> particleSettings;
    bool hasParticleSettings = false;
    mat4 previewTransform{1.0f};
};

class Scene {
public:
    Scene(float aspect, GameObject& initialObject);
    void activate(GameObject& object);
    Mesh& mesh() const { return activeObject.get().renderMesh(); }
    Mesh& sourceMesh() const { return activeObject.get().mesh(); }
    bool usesParticleMesh() const { return activeObject.get().usesParticleMesh(); }
    Camera& camera() { return previewCamera; }
    mat4 modelMatrix() const;

private:
    std::reference_wrapper<GameObject> activeObject;
    Camera previewCamera;
    Timer timer;
};
