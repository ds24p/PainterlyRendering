#pragma once

#include "../External/VkTemplate/Mesh.hpp"
#include "../Settings/ParametersController.hpp"

#include <cstdint>
#include <random>
#include <vector>

namespace painterly {

struct StrokeParticle {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 0.0f, 1.0f};
    glm::vec3 color{1.0f};
};

struct ParticleLayer {
    StrokeLayerSettings settings;
    std::vector<StrokeParticle> particles;
};

// One ParticleSystem represents one source mesh and keeps its stroke layers
// together as a single scene object. Particles are CPU data for later drawing.
class ParticleSystem {
public:
    ParticleSystem(const MeshData& sourceMesh,
        std::vector<StrokeLayerSettings> layerSettings,
        std::uint32_t randomSeed);

    const std::vector<ParticleLayer>& layers() const { return layers_; }
    MeshData renderMeshData() const;
    const glm::mat4& transform() const { return transform_; }
    void setTransform(const glm::mat4& transform) { transform_ = transform; }

private:
    std::vector<ParticleLayer> layers_;
    glm::mat4 transform_{1.0f};
};

} // namespace painterly
