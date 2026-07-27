#include "scan3d/SceneIO.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>

#include "scan3d/ModelIO.hpp"

namespace scan3d {

bool SceneIO::save(const Scene& scene, const ViewState& view,
                   const std::filesystem::path& path, std::string& error) {
    const auto parent=path.has_parent_path()?path.parent_path():std::filesystem::current_path();
    const std::string assetsName=path.stem().string()+"_assets";
    const auto assetsDir=parent/assetsName;
    std::error_code ec;
    std::filesystem::create_directories(assetsDir,ec);
    if (ec) { error="No se pudo crear la carpeta de recursos: "+ec.message(); return false; }

    std::ofstream out(path);
    if (!out) { error="No se pudo crear la escena: "+path.string(); return false; }
    out<<"SCAN3D_SCENE 1\n";
    out<<"CAMERA "<<view.cameraPosition.x<<' '<<view.cameraPosition.y<<' '<<view.cameraPosition.z<<' '
       <<view.cameraYaw<<' '<<view.cameraPitch<<' '<<view.fieldOfView<<'\n';
    out<<"SETTINGS "<<view.lighting<<' '<<view.animate<<'\n';
    out<<"SELECTED "<<scene.selectedId()<<'\n';
    out<<"COUNT "<<scene.objects().size()<<'\n';
    for (const auto& object:scene.objects()) {
        if (!object.mesh) continue;
        const std::string file="object_"+std::to_string(object.id)+".obj";
        std::string ioError;
        if (!ModelIO::saveOBJ(*object.mesh,assetsDir/file,ioError)) {
            error="No se pudo guardar el recurso "+file+": "+ioError; return false;
        }
        out<<"BEGIN_OBJECT\n";
        out<<"ID "<<object.id<<'\n';
        out<<"NAME "<<std::quoted(object.name)<<'\n';
        out<<"MESH "<<std::quoted((std::filesystem::path(assetsName)/file).generic_string())<<'\n';
        out<<"POSITION "<<object.transform.position.x<<' '<<object.transform.position.y<<' '<<object.transform.position.z<<'\n';
        out<<"ROTATION "<<object.transform.rotation.x<<' '<<object.transform.rotation.y<<' '<<object.transform.rotation.z<<'\n';
        out<<"SCALE "<<object.transform.scale.x<<' '<<object.transform.scale.y<<' '<<object.transform.scale.z<<'\n';
        out<<"AMBIENT "<<object.material.ambient.x<<' '<<object.material.ambient.y<<' '<<object.material.ambient.z<<'\n';
        out<<"DIFFUSE "<<object.material.diffuse.x<<' '<<object.material.diffuse.y<<' '<<object.material.diffuse.z<<'\n';
        out<<"SPECULAR "<<object.material.specular.x<<' '<<object.material.specular.y<<' '<<object.material.specular.z<<'\n';
        out<<"SHININESS "<<object.material.shininess<<'\n';
        out<<"MODE "<<static_cast<int>(object.renderMode)<<'\n';
        out<<"TEXTURE "<<object.textureEnabled<<' '<<std::quoted(object.texturePath)<<'\n';
        out<<"VISIBLE "<<object.visible<<'\n';
        out<<"END_OBJECT\n";
    }
    if (!out) { error="Error al escribir la escena."; return false; }
    error.clear(); return true;
}

bool SceneIO::load(Scene& scene, ViewState& view,
                   const std::filesystem::path& path, std::string& error) {
    std::ifstream in(path);
    if (!in) { error="No se pudo abrir la escena: "+path.string(); return false; }
    std::string magic; int version=0;
    if (!(in>>magic>>version) || magic!="SCAN3D_SCENE" || version!=1) {
        error="Formato de escena no reconocido."; return false;
    }
    Scene loaded;
    int selectedId=-1,maxId=0;
    std::string tag;
    while (in>>tag) {
        if (tag=="CAMERA") {
            in>>view.cameraPosition.x>>view.cameraPosition.y>>view.cameraPosition.z
              >>view.cameraYaw>>view.cameraPitch>>view.fieldOfView;
        } else if (tag=="SETTINGS") in>>view.lighting>>view.animate;
        else if (tag=="SELECTED") in>>selectedId;
        else if (tag=="COUNT") { std::size_t ignored=0; in>>ignored; }
        else if (tag=="BEGIN_OBJECT") {
            SceneObject object;
            std::filesystem::path meshPath;
            while (in>>tag && tag!="END_OBJECT") {
                if (tag=="ID") in>>object.id;
                else if (tag=="NAME") in>>std::quoted(object.name);
                else if (tag=="MESH") { std::string p; in>>std::quoted(p); meshPath=p; }
                else if (tag=="POSITION") in>>object.transform.position.x>>object.transform.position.y>>object.transform.position.z;
                else if (tag=="ROTATION") in>>object.transform.rotation.x>>object.transform.rotation.y>>object.transform.rotation.z;
                else if (tag=="SCALE") in>>object.transform.scale.x>>object.transform.scale.y>>object.transform.scale.z;
                else if (tag=="AMBIENT") in>>object.material.ambient.x>>object.material.ambient.y>>object.material.ambient.z;
                else if (tag=="DIFFUSE") in>>object.material.diffuse.x>>object.material.diffuse.y>>object.material.diffuse.z;
                else if (tag=="SPECULAR") in>>object.material.specular.x>>object.material.specular.y>>object.material.specular.z;
                else if (tag=="SHININESS") in>>object.material.shininess;
                else if (tag=="MODE") { int mode=0; in>>mode; object.renderMode=static_cast<RenderMode>(mode); }
                else if (tag=="TEXTURE") in>>object.textureEnabled>>std::quoted(object.texturePath);
                else if (tag=="VISIBLE") in>>object.visible;
                else { std::string rest; std::getline(in,rest); }
            }
            if (meshPath.is_relative()) meshPath=path.parent_path()/meshPath;
            std::string ioError;
            object.mesh=ModelIO::load(meshPath,ioError);
            if (!object.mesh) { error="Recurso de escena inválido: "+ioError; return false; }
            maxId=std::max(maxId,object.id);
            loaded.objects().push_back(std::move(object));
        } else {
            std::string rest; std::getline(in,rest);
        }
    }
    loaded.setNextId(maxId+1);
    if (!loaded.selectId(selectedId) && !loaded.objects().empty()) loaded.selectIndex(0);
    scene=std::move(loaded);
    error.clear(); return true;
}

} // namespace scan3d
