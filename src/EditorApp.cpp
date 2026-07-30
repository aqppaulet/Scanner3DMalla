#include "scan3d/EditorApp.hpp"

#include <GL/freeglut.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <limits>
#include <vector>

#include "scan3d/ModelIO.hpp"

namespace scan3d {

EditorApp* EditorApp::instance_=nullptr;

void EditorApp::displayCallback(){instance_->display();}
void EditorApp::reshapeCallback(int w,int h){instance_->reshape(w,h);}
void EditorApp::keyboardCallback(unsigned char k,int,int){instance_->keyboard(k);}
void EditorApp::specialCallback(int k,int,int){instance_->special(k);}
void EditorApp::mouseCallback(int b,int s,int x,int y){instance_->mouse(b,s,x,y);}
void EditorApp::motionCallback(int x,int y){instance_->motion(x,y);}
void EditorApp::wheelCallback(int,int d,int,int){instance_->wheel(d);}
void EditorApp::idleCallback(){instance_->idle();}
void EditorApp::menuCallback(int v){instance_->menu(v);}

void EditorApp::run(int argc,char** argv) {
    instance_=this;
    glutInit(&argc,argv);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGBA|GLUT_DEPTH|GLUT_MULTISAMPLE);
    glutInitWindowSize(width_,height_);
    glutInitWindowPosition(60,35);
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE,GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutCreateWindow("Shining 3D Studio - Editor OpenGL");
    renderer_.initialize();
    glutDisplayFunc(displayCallback); glutReshapeFunc(reshapeCallback);
    glutKeyboardFunc(keyboardCallback); glutSpecialFunc(specialCallback);
    glutMouseFunc(mouseCallback); glutMotionFunc(motionCallback);
    glutMouseWheelFunc(wheelCallback); glutIdleFunc(idleCallback);
    createMenu();
    initialize(argc,argv);
    lastTimeMs_=glutGet(GLUT_ELAPSED_TIME);
    glutMainLoop();
    instance_=nullptr;
}

void EditorApp::initialize(int argc,char** argv) {
    bool explicitContent=false;
    for (int i=1;i<argc;++i) {
        const std::string arg=argv[i];
        if (arg=="--model"&&i+1<argc) { explicitContent|=loadModel(argv[++i]); }
        else if (arg=="--scene"&&i+1<argc) {
            defaultScene_=argv[++i]; loadScene(); explicitContent=true;
        } else if (arg=="--scan-dir"&&i+1<argc) {
            reconstructScans(argv[++i]); explicitContent=true;
        } else if (arg=="--help") {
            std::cout<<"Shining3DStudio [--model archivo] [--scene archivo] [--scan-dir carpeta]\n";
        }
    }
    if (!explicitContent) createDemoScene();
    updateWindowTitle();
}

void EditorApp::createMenu() {
    const int create=glutCreateMenu(menuCallback);
    glutAddMenuEntry("Cubo",101); glutAddMenuEntry("Esfera",102); glutAddMenuEntry("Cilindro",103);
    const int edit=glutCreateMenu(menuCallback);
    glutAddMenuEntry("Duplicar",201); glutAddMenuEntry("Eliminar",202);
    glutAddMenuEntry("Modo solido/wireframe/puntos",203);
    glutAddMenuEntry("Cambiar material",204); glutAddMenuEntry("Activar textura",205);
    glutAddMenuEntry("Voltear 180 grados en X",206);
    const int booleanMenu=glutCreateMenu(menuCallback);
    glutAddMenuEntry("Union con siguiente objeto",301);
    glutAddMenuEntry("Interseccion con siguiente objeto",302);
    glutAddMenuEntry("Diferencia con siguiente objeto",303);
    glutCreateMenu(menuCallback);
    glutAddSubMenu("Agregar",create); glutAddSubMenu("Editar seleccionado",edit);
    glutAddSubMenu("Operaciones booleanas",booleanMenu);
    glutAddMenuEntry("Cargar modelo...",401); glutAddMenuEntry("Reconstruir escaneos RGE/ASC",402);
    glutAddMenuEntry("Guardar escena",403); glutAddMenuEntry("Cargar escena",404);
    glutAddMenuEntry("Exportar seleccionado",405);
    glutAddMenuEntry("Iluminacion ON/OFF",406); glutAddMenuEntry("Animacion ON/OFF",407);
    glutAddMenuEntry("Salir",499); glutAttachMenu(GLUT_RIGHT_BUTTON);
}

void EditorApp::createDemoScene() {
    scene_.clear();
    const std::filesystem::path regionalScan="assets/models/shining_scan_regional.obj";
    const std::filesystem::path cleanScan="assets/models/shining_scan_clean.obj";
    const std::filesystem::path scan=std::filesystem::exists(regionalScan)
        ? regionalScan
        : (std::filesystem::exists(cleanScan)
            ? cleanScan
            : std::filesystem::path{"assets/models/shining_scan_reconstructed.obj"});
    if (std::filesystem::exists(scan)) {
        loadModel(scan);
        if (auto* o=scene_.selected()) {
            o->name="Escaneo Shining 3D";
            const Vec3 size=o->mesh->bounds.size();
            const float largest=std::max({size.x,size.y,size.z,1e-6f});
            const float scale=3.8f/largest;
            o->transform.scale={scale,scale,scale};
            o->transform.position={0.0f,-o->mesh->bounds.lower.y*scale,0.0f};
            o->texturePath=std::filesystem::absolute("assets/textures/checker.ppm").string();
            o->textureEnabled=false;
        }
    }
    auto& cube=scene_.addPrimitive("cube");
    cube.name="Cubo booleano"; cube.transform.position={-2.6f,0.6f,0}; cube.transform.scale={1.2f,1.2f,1.2f};
    auto& sphere=scene_.addPrimitive("sphere");
    sphere.name="Esfera booleano"; sphere.transform.position={-1.9f,0.8f,0}; sphere.transform.scale={1.25f,1.25f,1.25f};
    if (scene_.count()>2) scene_.selectIndex(0);
    setStatus("Escena demostrativa cargada");
}

bool EditorApp::loadModel(const std::filesystem::path& path) {
    std::string error;
    auto mesh=ModelIO::load(path,error);
    if (!mesh) { setStatus(error); std::cerr<<error<<'\n'; return false; }
    auto& object=scene_.addMesh(mesh,path.stem().string(),true);
    object.texturePath=std::filesystem::absolute("assets/textures/checker.ppm").string();
    setStatus("Modelo cargado: "+path.filename().string());
    return true;
}
void EditorApp::promptLoadModel() {
    std::cout<<"\nRuta de modelo ASC/OBJ/PLY/STL: "<<std::flush;
    std::string path; std::getline(std::cin,path);
    if (!path.empty()) loadModel(path); else setStatus("Carga cancelada");
}
void EditorApp::reconstructScans(const std::filesystem::path& directory) {
    std::vector<std::filesystem::path> ascFiles,rgeFiles;
    if (std::filesystem::is_directory(directory))
        for (const auto& e:std::filesystem::directory_iterator(directory))
            if (e.is_regular_file()) {
                if (e.path().extension()==".asc") ascFiles.push_back(e.path());
                else if (e.path().extension()==".rge") rgeFiles.push_back(e.path());
            }
    std::sort(ascFiles.begin(),ascFiles.end());
    std::sort(rgeFiles.begin(),rgeFiles.end());
    ReconstructionStats stats; std::string error;
    MeshPtr mesh;
    if (!rgeFiles.empty()) {
        std::cout<<"\nTriangulando "<<rgeFiles.size()<<" capturas RGE registradas...\n";
        OrderedReconstructionOptions options;
        options.pixelStride=1;
        options.maximumEdgeLength=2.0f;
        options.radialCropRadius=42.0f;
        options.radialCropCenterZ=386.0f;
        options.weldDistance=0.45f;
        options.minimumScanSupport=1;
        options.minimumComponentFaces=500;
        options.keepLargestComponent=false;
        options.smoothingIterations=2;
        options.rotateXDegrees=180.0f;
        options.detailRegionEnabled=true;
        options.detailTopFraction=0.50f;
        options.detailMaximumEdgeLength=2.8f;
        options.detailMinimumComponentFaces=40;
        options.detailSmoothingScale=0.15f;
        options.detailMaximumHoleEdges=24;
        mesh=reconstructRGE(rgeFiles,options,stats,error,
            [](const std::string& m){std::cout<<"  "<<m<<'\n';});
    } else {
        std::cout<<"\nReconstruyendo "<<ascFiles.size()<<" capturas ASC registradas...\n";
        ReconstructionOptions options;
        options.registrationFile="assets/registration/shining_transforms.txt";
        options.requireRegistration=true;
        mesh=reconstructASC(ascFiles,options,stats,error,
            [](const std::string& m){std::cout<<"  "<<m<<'\n';});
    }
    if (!mesh) { setStatus(error); return; }
    std::filesystem::create_directories("assets/models");
    ModelIO::saveOBJ(*mesh,"assets/models/shining_scan_regional.obj",error);
    ModelIO::savePLY(*mesh,"assets/models/shining_scan_regional.ply",error);
    auto& object=scene_.addMesh(mesh,"Escaneo regional cabeza y cabello",true);
    object.texturePath=std::filesystem::absolute("assets/textures/checker.ppm").string();
    setStatus(std::to_string(stats.inputPoints)+" puntos -> "+std::to_string(stats.outputFaces)+" caras");
}

ViewState EditorApp::viewState() const {
    return {camera_.position,camera_.yaw,camera_.pitch,camera_.fieldOfView,renderState_.lighting,animate_};
}
void EditorApp::applyViewState(const ViewState& v) {
    camera_.position=v.cameraPosition; camera_.yaw=v.cameraYaw; camera_.pitch=v.cameraPitch;
    camera_.fieldOfView=v.fieldOfView; renderState_.lighting=v.lighting; animate_=v.animate;
}
void EditorApp::saveScene() {
    std::filesystem::create_directories(defaultScene_.parent_path());
    std::string error;
    if (SceneIO::save(scene_,viewState(),defaultScene_,error))
        setStatus("Escena guardada: "+defaultScene_.string());
    else setStatus(error);
}
void EditorApp::loadScene() {
    ViewState state; std::string error;
    if (SceneIO::load(scene_,state,defaultScene_,error)) {
        applyViewState(state); setStatus("Escena cargada: "+defaultScene_.string());
    } else setStatus(error);
}
void EditorApp::exportSelected() {
    const auto* object=scene_.selected();
    if (!object||!object->mesh) { setStatus("No hay objeto seleccionado"); return; }
    std::filesystem::create_directories("output/models");
    const auto path=std::filesystem::path("output/models")/(object->name+".obj");
    std::string error;
    if (ModelIO::saveOBJ(*object->mesh,path,error,object->modelMatrix()))
        setStatus("Exportado: "+path.string());
    else setStatus(error);
}
void EditorApp::performBoolean(BooleanOperation operation) {
    if (scene_.count()<2||!scene_.selected()) { setStatus("CSG requiere dos objetos"); return; }
    const int aIndex=scene_.selectedIndex(),bIndex=(aIndex+1)%scene_.count();
    const SceneObject a=scene_.objects()[static_cast<std::size_t>(aIndex)];
    const SceneObject b=scene_.objects()[static_cast<std::size_t>(bIndex)];
    std::string error;
    setStatus("Calculando CSG...");
    auto mesh=booleanVoxelCSG(a,b,operation,52,error);
    if (!mesh) { setStatus(error); return; }
    const char* name=operation==BooleanOperation::Union?"Union":
                     operation==BooleanOperation::Intersection?"Interseccion":"Diferencia";
    auto& result=scene_.addMesh(mesh,name,false);
    result.material=materialPreset(4);
    setStatus(std::string("CSG ")+name+": "+std::to_string(mesh->faceCount())+" caras");
}
void EditorApp::executeUiAction(UiAction action) {
    switch (action) {
        case UiAction::OpenModel:promptLoadModel();break;
        case UiAction::SaveScene:saveScene();break;
        case UiAction::ExportObject:exportSelected();break;
        case UiAction::AddCube:scene_.addPrimitive("cube");setStatus("Cubo agregado");break;
        case UiAction::AddSphere:scene_.addPrimitive("sphere");setStatus("Esfera agregada");break;
        case UiAction::AddCylinder:scene_.addPrimitive("cylinder");setStatus("Cilindro agregado");break;
        case UiAction::SelectNext:scene_.selectNext();setStatus("Siguiente objeto seleccionado");break;
        case UiAction::Translate:keyboard('g');return;
        case UiAction::Rotate:keyboard('r');return;
        case UiAction::Scale:keyboard('s');return;
        case UiAction::Flip:keyboard('u');return;
        case UiAction::AxisX:keyboard('x');return;
        case UiAction::AxisY:keyboard('y');return;
        case UiAction::AxisZ:keyboard('z');return;
        case UiAction::Decrease:keyboard('-');return;
        case UiAction::Increase:keyboard('+');return;
        case UiAction::Duplicate:
            scene_.duplicateSelected();setStatus("Objeto duplicado");break;
        case UiAction::DeleteObject:
            if (scene_.deleteSelected()) setStatus("Objeto eliminado");
            else setStatus("No hay objeto seleccionado");
            break;
        case UiAction::RenderMode:keyboard('m');return;
        case UiAction::Material:keyboard('c');return;
        case UiAction::Texture:keyboard('n');return;
        case UiAction::Lighting:keyboard('l');return;
        case UiAction::ReconstructDetail:reconstructScans("assets/raw_scans");break;
        case UiAction::Animate:keyboard(' ');return;
        case UiAction::Help:keyboard('h');return;
        case UiAction::None:return;
    }
    updateWindowTitle();
    glutPostRedisplay();
}
void EditorApp::applyTransform(float sign) {
    auto* object=scene_.selected();
    if (!object) return;
    const int a=renderState_.activeAxis;
    if (renderState_.editMode==EditMode::Translate) object->transform.position[a]+=sign*0.18f;
    else if (renderState_.editMode==EditMode::Rotate) object->transform.rotation[a]+=sign*5.0f;
    else {
        const float factor=sign>0?1.08f:1.0f/1.08f;
        object->transform.scale[a]=std::max(0.01f,object->transform.scale[a]*factor);
    }
}
void EditorApp::selectAt(int x,int y) {
    const Vec3 direction=camera_.rayDirection(static_cast<float>(x),static_cast<float>(y),
                                               static_cast<float>(width_),static_cast<float>(height_));
    float best=std::numeric_limits<float>::infinity(); int bestIndex=-1;
    for (int i=0;i<scene_.count();++i) {
        float t=0;
        if (intersectRayAABB(camera_.position,direction,scene_.objects()[static_cast<std::size_t>(i)].worldBounds(),t)&&t<best) {
            best=t; bestIndex=i;
        }
    }
    if (bestIndex>=0) { scene_.selectIndex(bestIndex); setStatus("Objeto seleccionado"); }
}
void EditorApp::setStatus(std::string message) {
    renderState_.status=std::move(message); statusTicks_=360;
}
void EditorApp::updateWindowTitle() const {
    glutSetWindowTitle(("Shining 3D Studio | "+std::to_string(scene_.count())+" objetos").c_str());
}

void EditorApp::display() {
    renderer_.draw(scene_,camera_,renderState_); glutSwapBuffers();
}
void EditorApp::reshape(int w,int h) {
    width_=w;height_=std::max(1,h);renderer_.resize(width_,height_);
}
void EditorApp::keyboard(unsigned char key) {
    const unsigned char k=static_cast<unsigned char>(std::tolower(key));
    if (key==27) { glutLeaveMainLoop(); return; }
    if (key==8||key==127) scene_.deleteSelected();
    else if (key=='+'||key=='=') applyTransform(1);
    else if (key=='-'||key=='_') applyTransform(-1);
    else if (key=='\t') scene_.selectNext();
    else if (k=='1') scene_.addPrimitive("cube");
    else if (k=='2') scene_.addPrimitive("sphere");
    else if (k=='3') scene_.addPrimitive("cylinder");
    else if (k=='o') promptLoadModel();
    else if (k=='g') renderState_.editMode=EditMode::Translate;
    else if (k=='r') renderState_.editMode=EditMode::Rotate;
    else if (k=='s') renderState_.editMode=EditMode::Scale;
    else if (k=='u') {
        if (auto* o=scene_.selected()) {
            o->transform.rotation.x+=180.0f;
            setStatus("Objeto volteado 180 grados en X");
        }
    }
    else if (k=='x') renderState_.activeAxis=0;
    else if (k=='y') renderState_.activeAxis=1;
    else if (k=='z') renderState_.activeAxis=2;
    else if (k=='w') camera_.moveForward(0.3f);
    else if (k=='a') camera_.moveRight(-0.3f);
    else if (k=='d') camera_.moveRight(0.3f);
    else if (k=='q') camera_.moveUp(-0.3f);
    else if (k=='e') camera_.moveUp(0.3f);
    else if (k=='v') scene_.duplicateSelected();
    else if (k=='m') {
        if (auto* o=scene_.selected()) o->renderMode=static_cast<RenderMode>((static_cast<int>(o->renderMode)+1)%3);
    } else if (k=='c') {
        if (auto* o=scene_.selected()) o->material=materialPreset(++materialIndex_);
    } else if (k=='n') {
        if (auto* o=scene_.selected()) {
            if (o->texturePath.empty()) o->texturePath=std::filesystem::absolute("assets/textures/checker.ppm").string();
            o->textureEnabled=!o->textureEnabled;
        }
    } else if (k=='l') renderState_.lighting=!renderState_.lighting;
    else if (k=='h') renderState_.showHelp=!renderState_.showHelp;
    else if (key==' ') animate_=!animate_;
    updateWindowTitle(); glutPostRedisplay();
}
void EditorApp::special(int key) {
    if (key==GLUT_KEY_LEFT) camera_.rotate(-3,0);
    else if (key==GLUT_KEY_RIGHT) camera_.rotate(3,0);
    else if (key==GLUT_KEY_UP) camera_.rotate(0,3);
    else if (key==GLUT_KEY_DOWN) camera_.rotate(0,-3);
    else if (key==GLUT_KEY_F2) saveScene();
    else if (key==GLUT_KEY_F3) loadScene();
    else if (key==GLUT_KEY_F4) exportSelected();
    else if (key==GLUT_KEY_F5) performBoolean(BooleanOperation::Union);
    else if (key==GLUT_KEY_F6) performBoolean(BooleanOperation::Intersection);
    else if (key==GLUT_KEY_F7) performBoolean(BooleanOperation::Difference);
    else if (key==GLUT_KEY_F8) reconstructScans("assets/raw_scans");
    updateWindowTitle(); glutPostRedisplay();
}
void EditorApp::mouse(int button,int state,int x,int y) {
    if (button!=GLUT_LEFT_BUTTON) return;
    if (state==GLUT_DOWN) {
        const UiAction action=renderer_.hitTest(x,y);
        if (action!=UiAction::None) {
            mouseDown_=false;
            mouseDragged_=false;
            executeUiAction(action);
            return;
        }
        mouseDown_=true;mouseDragged_=false;mouseX_=x;mouseY_=y;
    } else {
        if (mouseDown_&&!mouseDragged_) selectAt(x,y);
        mouseDown_=false;
    }
    glutPostRedisplay();
}
void EditorApp::motion(int x,int y) {
    if (!mouseDown_) return;
    const int dx=x-mouseX_,dy=y-mouseY_;
    if (std::abs(dx)+std::abs(dy)>1) mouseDragged_=true;
    camera_.rotate(dx*0.25f,-dy*0.25f);mouseX_=x;mouseY_=y;glutPostRedisplay();
}
void EditorApp::wheel(int direction) { camera_.moveForward(direction*0.45f);glutPostRedisplay(); }
void EditorApp::idle() {
    const int now=glutGet(GLUT_ELAPSED_TIME);
    const float dt=static_cast<float>(now-lastTimeMs_)/1000.0f; lastTimeMs_=now;
    if (animate_&&!scene_.objects().empty()) scene_.objects().front().transform.rotation.y+=18.0f*dt;
    if (statusTicks_>0&&--statusTicks_==0) renderState_.status.clear();
    glutPostRedisplay();
}
void EditorApp::menu(int value) {
    switch(value) {
        case 101:scene_.addPrimitive("cube");break; case 102:scene_.addPrimitive("sphere");break;
        case 103:scene_.addPrimitive("cylinder");break; case 201:scene_.duplicateSelected();break;
        case 202:scene_.deleteSelected();break; case 203:keyboard('m');break;
        case 204:keyboard('c');break; case 205:keyboard('n');break;
        case 206:keyboard('u');break;
        case 301:performBoolean(BooleanOperation::Union);break;
        case 302:performBoolean(BooleanOperation::Intersection);break;
        case 303:performBoolean(BooleanOperation::Difference);break;
        case 401:promptLoadModel();break; case 402:reconstructScans("assets/raw_scans");break;
        case 403:saveScene();break; case 404:loadScene();break; case 405:exportSelected();break;
        case 406:renderState_.lighting=!renderState_.lighting;break;
        case 407:animate_=!animate_;break; case 499:glutLeaveMainLoop();break;
        default:break;
    }
    updateWindowTitle();glutPostRedisplay();
}

} // namespace scan3d
