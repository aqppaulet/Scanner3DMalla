#pragma once

#include <filesystem>
#include <string>

#include "scan3d/Scene.hpp"

namespace scan3d {

struct ViewState {
    Vec3 cameraPosition{0.0f,1.5f,8.0f};
    float cameraYaw=-90.0f;
    float cameraPitch=-8.0f;
    float fieldOfView=55.0f;
    bool lighting=true;
    bool animate=false;
};

class SceneIO {
public:
    static bool save(const Scene& scene, const ViewState& view,
                     const std::filesystem::path& path, std::string& error);
    static bool load(Scene& scene, ViewState& view,
                     const std::filesystem::path& path, std::string& error);
};

} // namespace scan3d

