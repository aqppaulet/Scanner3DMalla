#include "scan3d/Scene.hpp"

#include <algorithm>
#include <cctype>

namespace scan3d {

SceneObject& Scene::addMesh(MeshPtr mesh, std::string name, bool fitToView) {
    SceneObject object;
    object.id=allocateId();
    object.name=std::move(name);
    object.mesh=std::move(mesh);
    object.material=materialPreset((object.id-1)%6);
    if (fitToView && object.mesh && object.mesh->bounds.valid()) {
        const Vec3 size=object.mesh->bounds.size();
        const float largest=std::max({size.x,size.y,size.z,1e-6f});
        const float s=4.0f/largest;
        object.transform.scale={s,s,s};
        object.transform.position=-object.mesh->bounds.center()*s;
    }
    objects_.push_back(std::move(object));
    selectedIndex_=static_cast<int>(objects_.size())-1;
    return objects_.back();
}

SceneObject& Scene::addPrimitive(const std::string& primitive) {
    std::string p=primitive;
    std::transform(p.begin(),p.end(),p.begin(),[](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    if (p=="sphere" || p=="esfera") return addMesh(makeSphere(),"Esfera",false);
    if (p=="cylinder" || p=="cilindro") return addMesh(makeCylinder(),"Cilindro",false);
    return addMesh(makeCube(),"Cubo",false);
}

SceneObject* Scene::selected() {
    return selectedIndex_>=0 && selectedIndex_<count()?&objects_[static_cast<std::size_t>(selectedIndex_)]:nullptr;
}
const SceneObject* Scene::selected() const {
    return selectedIndex_>=0 && selectedIndex_<count()?&objects_[static_cast<std::size_t>(selectedIndex_)]:nullptr;
}
SceneObject* Scene::objectById(int id) {
    auto it=std::find_if(objects_.begin(),objects_.end(),[id](const auto& o){return o.id==id;});
    return it==objects_.end()?nullptr:&*it;
}
const SceneObject* Scene::objectById(int id) const {
    auto it=std::find_if(objects_.begin(),objects_.end(),[id](const auto& o){return o.id==id;});
    return it==objects_.end()?nullptr:&*it;
}
bool Scene::selectIndex(int index) {
    if (index<0 || index>=count()) return false;
    selectedIndex_=index; return true;
}
bool Scene::selectId(int id) {
    for (int i=0;i<count();++i) if (objects_[static_cast<std::size_t>(i)].id==id) return selectIndex(i);
    return false;
}
bool Scene::selectNext(int direction) {
    if (objects_.empty()) { selectedIndex_=-1; return false; }
    if (selectedIndex_<0) selectedIndex_=0;
    else selectedIndex_=(selectedIndex_+direction+count())%count();
    return true;
}
bool Scene::deleteSelected() {
    if (!selected()) return false;
    objects_.erase(objects_.begin()+selectedIndex_);
    if (objects_.empty()) selectedIndex_=-1;
    else selectedIndex_=std::min(selectedIndex_,count()-1);
    return true;
}
SceneObject* Scene::duplicateSelected() {
    const SceneObject* source=selected();
    if (!source) return nullptr;
    SceneObject copy=*source;
    copy.id=allocateId();
    copy.name+="_copia";
    copy.transform.position.x+=0.7f;
    objects_.push_back(std::move(copy));
    selectedIndex_=count()-1;
    return &objects_.back();
}
void Scene::clear() {
    objects_.clear(); selectedIndex_=-1; nextId_=1;
}

Material materialPreset(int index) {
    static const Vec3 colors[]={
        {0.22f,0.64f,0.88f},{0.92f,0.42f,0.25f},{0.36f,0.78f,0.48f},
        {0.75f,0.45f,0.90f},{0.93f,0.75f,0.24f},{0.72f,0.74f,0.78f}
    };
    const Vec3 d=colors[(index%6+6)%6];
    return {d*0.24f,d,{0.88f,0.88f,0.88f},48.0f};
}

std::string renderModeName(RenderMode mode) {
    switch (mode) {
        case RenderMode::Solid:return "Sólido";
        case RenderMode::Wireframe:return "Wireframe";
        case RenderMode::Points:return "Puntos";
    }
    return "?";
}

} // namespace scan3d

