#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "scan3d/Math.hpp"

namespace scan3d {

enum class PrimitiveType { Triangles, Points };

struct Vertex {
    Vec3 position{};
    Vec3 normal{0.0f,1.0f,0.0f};
    Vec2 uv{};
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    PrimitiveType primitive = PrimitiveType::Triangles;
    std::string format = "GENERATED";
    std::string sourcePath;
    AABB bounds;

    std::size_t faceCount() const { return indices.size()/3; }
    void updateBounds();
    void recomputeNormals();
    void generatePlanarUVs();
};

using MeshPtr = std::shared_ptr<Mesh>;

MeshPtr makeCube(float size=1.0f);
MeshPtr makeSphere(float radius=0.5f, int slices=32, int stacks=18);
MeshPtr makeCylinder(float radius=0.5f, float height=1.0f, int slices=32);

} // namespace scan3d

