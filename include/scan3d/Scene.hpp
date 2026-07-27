#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "scan3d/Mesh.hpp"

namespace scan3d {

enum class RenderMode { Solid=0, Wireframe=1, Points=2 };
enum class EditMode { Translate=0, Rotate=1, Scale=2 };

struct Material {
    Vec3 ambient{0.16f,0.18f,0.22f};
    Vec3 diffuse{0.36f,0.68f,0.86f};
    Vec3 specular{0.85f,0.85f,0.85f};
    float shininess=48.0f;
};

struct SceneObject {
    int id=0;
    std::string name="Objeto";
    MeshPtr mesh;
    Transform transform;
    Material material;
    RenderMode renderMode=RenderMode::Solid;
    std::string texturePath;
    bool textureEnabled=false;
    bool visible=true;

    Mat4 modelMatrix() const { return transform.matrix(); }
    AABB worldBounds() const {
        return mesh?transformed(mesh->bounds,modelMatrix()):AABB{};
    }
};

class Scene {
public:
    SceneObject& addMesh(MeshPtr mesh, std::string name, bool fitToView=true);
    SceneObject& addPrimitive(const std::string& primitive);
    SceneObject* selected();
    const SceneObject* selected() const;
    SceneObject* objectById(int id);
    const SceneObject* objectById(int id) const;
    bool selectIndex(int index);
    bool selectId(int id);
    bool selectNext(int direction=1);
    bool deleteSelected();
    SceneObject* duplicateSelected();
    void clear();

    std::vector<SceneObject>& objects() { return objects_; }
    const std::vector<SceneObject>& objects() const { return objects_; }
    int selectedIndex() const { return selectedIndex_; }
    int selectedId() const { const auto* o=selected(); return o?o->id:-1; }
    int count() const { return static_cast<int>(objects_.size()); }
    int allocateId() { return nextId_++; }
    void setNextId(int value) { nextId_=value; }

private:
    std::vector<SceneObject> objects_;
    int selectedIndex_=-1;
    int nextId_=1;
};

Material materialPreset(int index);
std::string renderModeName(RenderMode mode);

} // namespace scan3d

