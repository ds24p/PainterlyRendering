#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace painterly {
using std::array;
using std::filesystem::path;
using std::size_t;
using std::uint32_t;
using std::vector;

struct ModelVertex {
    array<float, 3> position;
    array<float, 3> normal;
    array<float, 2> uv{};
};

struct ObjModel {
    vector<ModelVertex> vertices;
    vector<uint32_t> indices;
    size_t sourcePositionCount{};
    bool hasUVs{};
};

// Throws std::runtime_error with the source path on failure.
ObjModel loadObjModel(const path& path);

} // namespace painterly
