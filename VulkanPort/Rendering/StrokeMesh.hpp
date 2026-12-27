#pragma once

#include "../External/VkTemplate/Mesh.hpp"

#include <memory>
#include <vector>

namespace painterly {

// GPU-side counterpart of assets/script/StrokeMesh.coffee. Stroke layer
// geometry is supplied by the caller; this class owns the resulting meshes.
class StrokeMesh {
public:
    StrokeMesh(VkDevice device,
        VkPhysicalDevice physicalDevice,
        const MeshData& originalGeometry,
        float borderSize,
        const std::vector<MeshData>& strokeLayerGeometry = {});

    const Mesh& depthMesh() const { return *depthMesh_; }
    const Mesh& outlineMesh() const { return *outlineMesh_; }
    const std::vector<std::unique_ptr<Mesh>>& strokeLayerMeshes() const {
        return strokeLayerMeshes_;
    }

    void setOriginalMeshVisible(bool visible) { originalMeshVisible_ = visible; }
    bool originalMeshVisible() const { return originalMeshVisible_; }
    void setDepthMeshVisible(bool visible) { depthMeshVisible_ = visible; }
    bool depthMeshVisible() const { return depthMeshVisible_; }
    void setStrokeMeshesVisible(bool visible) { strokeMeshesVisible_ = visible; }
    bool strokeMeshesVisible() const { return strokeMeshesVisible_; }

    void setPosition(const glm::vec3& position) { position_ = position; }
    const glm::vec3& position() const { return position_; }

private:
    std::unique_ptr<Mesh> depthMesh_;
    std::unique_ptr<Mesh> outlineMesh_;
    std::vector<std::unique_ptr<Mesh>> strokeLayerMeshes_;
    bool originalMeshVisible_ = true;
    bool depthMeshVisible_ = true;
    bool strokeMeshesVisible_ = true;
    glm::vec3 position_{0.0f};
};

} // namespace painterly
