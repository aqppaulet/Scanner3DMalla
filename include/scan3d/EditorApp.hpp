#pragma once

#include <filesystem>
#include <string>

#include "scan3d/Camera.hpp"
#include "scan3d/Renderer.hpp"
#include "scan3d/SceneIO.hpp"
#include "scan3d/Voxel.hpp"

namespace scan3d {

class EditorApp {
public:
    void run(int argc,char** argv);

private:
    static EditorApp* instance_;
    static void displayCallback();
    static void reshapeCallback(int width,int height);
    static void keyboardCallback(unsigned char key,int x,int y);
    static void specialCallback(int key,int x,int y);
    static void mouseCallback(int button,int state,int x,int y);
    static void motionCallback(int x,int y);
    static void wheelCallback(int wheel,int direction,int x,int y);
    static void idleCallback();
    static void menuCallback(int value);

    void initialize(int argc,char** argv);
    void createMenu();
    void display();
    void reshape(int width,int height);
    void keyboard(unsigned char key);
    void special(int key);
    void mouse(int button,int state,int x,int y);
    void motion(int x,int y);
    void wheel(int direction);
    void idle();
    void menu(int value);

    void createDemoScene();
    bool loadModel(const std::filesystem::path& path);
    void promptLoadModel();
    void reconstructScans(const std::filesystem::path& directory);
    void saveScene();
    void loadScene();
    void exportSelected();
    void performBoolean(BooleanOperation operation);
    void executeUiAction(UiAction action);
    void applyTransform(float sign);
    void selectAt(int x,int y);
    void setStatus(std::string message);
    void updateWindowTitle() const;
    ViewState viewState() const;
    void applyViewState(const ViewState& state);

    Scene scene_;
    Camera camera_;
    Renderer renderer_;
    RenderState renderState_;
    int width_=1280,height_=760;
    bool mouseDown_=false,mouseDragged_=false;
    int mouseX_=0,mouseY_=0;
    bool animate_=false;
    int lastTimeMs_=0;
    int statusTicks_=0;
    int materialIndex_=0;
    std::filesystem::path defaultScene_="scenes/escena_demo.scene3d";
};

} // namespace scan3d
