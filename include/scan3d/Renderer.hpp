#pragma once

#include <string>
#include <vector>

#include "scan3d/Camera.hpp"
#include "scan3d/Scene.hpp"
#include "scan3d/Texture.hpp"

namespace scan3d {

struct RenderState {
    bool lighting=true;
    bool showGrid=true;
    bool showHelp=true;
    EditMode editMode=EditMode::Translate;
    int activeAxis=0;
    std::string status;
};

enum class UiAction {
    None,
    OpenModel,SaveScene,ExportObject,
    AddCube,AddSphere,AddCylinder,SelectNext,
    Translate,Rotate,Scale,Flip,
    AxisX,AxisY,AxisZ,Decrease,Increase,
    Duplicate,DeleteObject,RenderMode,Material,Texture,Lighting,
    ReconstructDetail,Animate,Help
};

class Renderer {
public:
    void initialize();
    void resize(int width,int height);
    void draw(const Scene& scene,const Camera& camera,const RenderState& state);
    UiAction hitTest(int x,int y) const;

private:
    void setupCamera(const Camera& camera) const;
    void setupLighting(bool enabled) const;
    void drawGrid() const;
    void drawObject(const SceneObject& object,bool selected);
    void drawBounds(const AABB& box) const;
    void drawGizmo(float length) const;
    void drawOverlay(const Scene& scene,const Camera& camera,const RenderState& state) const;
    void text(float x,float y,const std::string& value,void* font= nullptr) const;

    int width_=1280;
    int height_=720;
    TextureCache textures_;
};

} // namespace scan3d
