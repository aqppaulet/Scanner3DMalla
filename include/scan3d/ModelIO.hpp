#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

#include "scan3d/Mesh.hpp"

namespace scan3d {

struct LoadOptions {
    std::size_t maxPointCount = 750000;
};

class ModelIO {
public:
    static MeshPtr load(const std::filesystem::path& path, std::string& error,
                        const LoadOptions& options={});
    static bool saveOBJ(const Mesh& mesh, const std::filesystem::path& path,
                        std::string& error, const Mat4& transform=Mat4::identity());
    static bool savePLY(const Mesh& mesh, const std::filesystem::path& path,
                        std::string& error, const Mat4& transform=Mat4::identity());

private:
    static MeshPtr loadASC(const std::filesystem::path&, std::string&, const LoadOptions&);
    static MeshPtr loadOBJ(const std::filesystem::path&, std::string&);
    static MeshPtr loadPLY(const std::filesystem::path&, std::string&);
    static MeshPtr loadSTL(const std::filesystem::path&, std::string&);
};

} // namespace scan3d

