#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "scan3d/ModelIO.hpp"
#include "scan3d/SceneIO.hpp"
#include "scan3d/Voxel.hpp"

namespace {
int failures=0;
void check(bool condition,const std::string& message) {
    if (!condition) { std::cerr<<"FALLO: "<<message<<'\n'; ++failures; }
}
bool near(float a,float b,float eps=1e-4f){return std::abs(a-b)<eps;}
}

int main() {
    using namespace scan3d;
    const Mat4 m=Mat4::translation({1,2,3})*Mat4::scaling({2,2,2});
    const Vec3 p=transformPoint(m,{1,1,1});
    check(near(p.x,3)&&near(p.y,4)&&near(p.z,5),"matriz homogénea TRS");

    auto cube=makeCube(2.0f);
    check(cube->vertices.size()==8&&cube->faceCount()==12,"primitiva cubo");
    check(near(cube->bounds.lower.x,-1)&&near(cube->bounds.upper.x,1),"límites del cubo");

    const auto dir=std::filesystem::current_path()/"test_artifacts";
    std::filesystem::create_directories(dir);
    std::string error;
    check(ModelIO::saveOBJ(*cube,dir/"cube.obj",error),"exportación OBJ: "+error);
    auto loaded=ModelIO::load(dir/"cube.obj",error);
    check(loaded&&loaded->faceCount()==12,"lectura OBJ: "+error);
    check(ModelIO::savePLY(*cube,dir/"cube.ply",error),"exportación PLY: "+error);
    loaded=ModelIO::load(dir/"cube.ply",error);
    check(loaded&&loaded->faceCount()==12,"lectura PLY: "+error);

    {
        std::ofstream asc(dir/"Escanear_Project1_scan_99.asc");
        asc<<"1 2 3 0 1 0\n";
        std::ofstream registration(dir/"registration.txt");
        registration<<"99 1 0 0 10 0 1 0 0 0 0 1 0 0 0 0 1\n";
    }
    ReconstructionOptions reconstruction;
    reconstruction.voxelSize=1.0f;
    reconstruction.minimumSamplesPerVoxel=1;
    reconstruction.registrationFile=dir/"registration.txt";
    reconstruction.requireRegistration=true;
    ReconstructionStats reconstructionStats;
    auto registered=reconstructASC({dir/"Escanear_Project1_scan_99.asc"},
                                   reconstruction,reconstructionStats,error);
    check(registered&&registered->bounds.lower.x>=11.0f&&
          reconstructionStats.registeredFiles==1,
          "aplicación de matriz de registro ASC: "+error);

    Scene scene;
    scene.addMesh(makeCube(),"A",false).transform.position={-0.25f,0,0};
    scene.addMesh(makeCube(),"B",false).transform.position={0.25f,0,0};
    auto result=booleanVoxelCSG(scene.objects()[0],scene.objects()[1],
                               BooleanOperation::Intersection,24,error);
    check(result&&result->faceCount()>0,"intersección CSG: "+error);

    ViewState view;
    check(SceneIO::save(scene,view,dir/"test.scene3d",error),"guardar escena: "+error);
    Scene restored; ViewState restoredView;
    check(SceneIO::load(restored,restoredView,dir/"test.scene3d",error),"cargar escena: "+error);
    check(restored.count()==2,"cantidad de objetos restaurada");

    if (failures==0) std::cout<<"Todas las pruebas del núcleo pasaron.\n";
    return failures==0?0:1;
}
