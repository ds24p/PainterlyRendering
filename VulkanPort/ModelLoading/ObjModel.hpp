#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace painterly {

using std::array;
using std::vector;

struct ModelVertex {
    array<float, 3> position;
    array<float, 3> normal;
    array<float, 2> uv{};
};

struct ObjModel {
    std::size_t sourcePositionCount{};
    bool hasUVs{};
    vector<ModelVertex> vertices;
    vector<std::uint32_t> indices;
};

// Throws std::runtime_error with the source path on failure.
ObjModel loadObjModel(const std::filesystem::path& path);

} // namespace painterly
