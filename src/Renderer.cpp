#include "scan3d/Renderer.hpp"

#include <GL/freeglut.h>

#include <array>
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace scan3d {
namespace {

struct UiButton {
    UiAction action=UiAction::None;
    int x=0,y=0,width=0,height=0;
    const char* label="";
    int palette=0;
};

std::vector<UiButton> uiButtons(int width) {
    std::vector<UiButton> buttons={
        {UiAction::OpenModel,205,25,70,50,"ABRIR",0},
        {UiAction::SaveScene,280,25,70,50,"GUARDAR",0},
        {UiAction::ExportObject,355,25,70,50,"EXPORTAR",0},
        {UiAction::AddCube,445,25,70,50,"CUBO",1},
        {UiAction::AddSphere,520,25,70,50,"ESFERA",1},
        {UiAction::AddCylinder,595,25,70,50,"CILINDRO",1},
        {UiAction::Translate,685,25,70,50,"MOVER",2},
        {UiAction::Rotate,760,25,70,50,"ROTAR",2},
        {UiAction::Scale,835,25,70,50,"ESCALA",2},
        {UiAction::Flip,910,25,70,50,"VOLTEAR",2},
        {UiAction::SelectNext,985,25,62,50,"SIG.",3}
    };
    const int sideX=std::max(8,width-214);
    buttons.insert(buttons.end(),{
        {UiAction::AxisX,sideX+10,178,58,40,"EJE X",4},
        {UiAction::AxisY,sideX+73,178,58,40,"EJE Y",4},
        {UiAction::AxisZ,sideX+136,178,58,40,"EJE Z",4},
        {UiAction::Decrease,sideX+10,228,89,42,"- PASO",2},
        {UiAction::Increase,sideX+105,228,89,42,"+ PASO",2},
        {UiAction::Duplicate,sideX+10,294,89,42,"DUPLICAR",3},
        {UiAction::DeleteObject,sideX+105,294,89,42,"BORRAR",5},
        {UiAction::RenderMode,sideX+10,344,89,42,"VISTA",3},
        {UiAction::Material,sideX+105,344,89,42,"COLOR",1},
        {UiAction::Texture,sideX+10,394,89,42,"TEXTURA",1},
        {UiAction::Lighting,sideX+105,394,89,42,"LUZ",4},
        {UiAction::ReconstructDetail,sideX+10,460,184,52,"DETALLE CABELLO",6},
        {UiAction::Animate,sideX+10,520,89,42,"ANIMAR",3},
        {UiAction::Help,sideX+105,520,89,42,"AYUDA",3}
    });
    return buttons;
}

std::array<float,3> paletteColor(int palette,bool active) {
    static constexpr std::array<std::array<float,3>,7> colors{{
        {0.12f,0.48f,0.86f},
        {0.58f,0.30f,0.86f},
        {0.95f,0.48f,0.16f},
        {0.10f,0.62f,0.68f},
        {0.18f,0.68f,0.38f},
        {0.88f,0.24f,0.30f},
        {0.92f,0.32f,0.64f}
    }};
    auto color=colors[static_cast<std::size_t>(std::clamp(palette,0,6))];
    if (!active) for (auto& channel:color) channel*=0.54f;
    return color;
}

} // namespace

void Renderer::initialize() {
    glClearColor(0.035f,0.045f,0.065f,1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE,GL_TRUE);
#ifdef GL_MULTISAMPLE
    glEnable(GL_MULTISAMPLE);
#endif
    glShadeModel(GL_SMOOTH);
}
void Renderer::resize(int width,int height) {
    width_=width; height_=std::max(1,height);
    glViewport(0,0,width_,height_);
}

UiAction Renderer::hitTest(int x,int y) const {
    for (const auto& button:uiButtons(width_))
        if (x>=button.x&&x<button.x+button.width&&
            y>=button.y&&y<button.y+button.height)
            return button.action;
    return UiAction::None;
}
void Renderer::setupCamera(const Camera& c) const {
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    gluPerspective(c.fieldOfView,static_cast<double>(width_)/height_,0.02,5000.0);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    const Vec3 f=c.forward(),u=c.up();
    gluLookAt(c.position.x,c.position.y,c.position.z,
              c.position.x+f.x,c.position.y+f.y,c.position.z+f.z,
              u.x,u.y,u.z);
}
void Renderer::setupLighting(bool enabled) const {
    if (!enabled) { glDisable(GL_LIGHTING); return; }
    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0);
    const GLfloat global[]={0.16f,0.17f,0.21f,1};
    const GLfloat diffuse[]={0.95f,0.93f,0.88f,1};
    const GLfloat specular[]={1,1,1,1};
    const GLfloat position[]={5,8,7,1};
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT,global);
    glLightfv(GL_LIGHT0,GL_DIFFUSE,diffuse);
    glLightfv(GL_LIGHT0,GL_SPECULAR,specular);
    glLightfv(GL_LIGHT0,GL_POSITION,position);
}
void Renderer::drawGrid() const {
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glLineWidth(1); glColor3f(0.18f,0.22f,0.29f);
    glBegin(GL_LINES);
    for (int i=-10;i<=10;++i) {
        glVertex3f(static_cast<float>(i),0,-10); glVertex3f(static_cast<float>(i),0,10);
        glVertex3f(-10,0,static_cast<float>(i)); glVertex3f(10,0,static_cast<float>(i));
    }
    glEnd();
}
void Renderer::drawGizmo(float length) const {
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glLineWidth(3.0f);
    glBegin(GL_LINES);
    glColor3f(0.95f,0.2f,0.2f); glVertex3f(0,0,0); glVertex3f(length,0,0);
    glColor3f(0.25f,0.95f,0.35f); glVertex3f(0,0,0); glVertex3f(0,length,0);
    glColor3f(0.25f,0.5f,1.0f); glVertex3f(0,0,0); glVertex3f(0,0,length);
    glEnd(); glLineWidth(1.0f);
}
void Renderer::drawBounds(const AABB& b) const {
    if (!b.valid()) return;
    const Vec3 p[8]={
        {b.lower.x,b.lower.y,b.lower.z},{b.upper.x,b.lower.y,b.lower.z},
        {b.upper.x,b.upper.y,b.lower.z},{b.lower.x,b.upper.y,b.lower.z},
        {b.lower.x,b.lower.y,b.upper.z},{b.upper.x,b.lower.y,b.upper.z},
        {b.upper.x,b.upper.y,b.upper.z},{b.lower.x,b.upper.y,b.upper.z}};
    const int e[][2]={{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},{0,4},{1,5},{2,6},{3,7}};
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glColor3f(1.0f,0.72f,0.12f); glLineWidth(2);
    glBegin(GL_LINES); for (auto edge:e) { glVertex3f(p[edge[0]].x,p[edge[0]].y,p[edge[0]].z); glVertex3f(p[edge[1]].x,p[edge[1]].y,p[edge[1]].z); } glEnd();
    glLineWidth(1);
}
void Renderer::drawObject(const SceneObject& object,bool selected) {
    if (!object.mesh||!object.visible) return;
    const Mesh& mesh=*object.mesh;
    glPushMatrix(); glMultMatrixf(object.modelMatrix().data());
    const GLfloat ambient[]={object.material.ambient.x,object.material.ambient.y,object.material.ambient.z,1};
    const GLfloat diffuse[]={object.material.diffuse.x,object.material.diffuse.y,object.material.diffuse.z,1};
    const GLfloat specular[]={object.material.specular.x,object.material.specular.y,object.material.specular.z,1};
    glMaterialfv(GL_FRONT_AND_BACK,GL_AMBIENT,ambient);
    glMaterialfv(GL_FRONT_AND_BACK,GL_DIFFUSE,diffuse);
    glMaterialfv(GL_FRONT_AND_BACK,GL_SPECULAR,specular);
    glMaterialf(GL_FRONT_AND_BACK,GL_SHININESS,object.material.shininess);
    glColor3f(object.material.diffuse.x,object.material.diffuse.y,object.material.diffuse.z);

    bool textured=false;
    if (object.textureEnabled&&!object.texturePath.empty()) {
        std::string error;
        const unsigned id=textures_.get(object.texturePath,error);
        if (id) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D,id); glTexEnvi(GL_TEXTURE_ENV,GL_TEXTURE_ENV_MODE,GL_MODULATE); textured=true; }
    }
    if (!textured) glDisable(GL_TEXTURE_2D);

    const bool pointMesh=mesh.primitive==PrimitiveType::Points||object.renderMode==RenderMode::Points;
    if (pointMesh) {
        glDisable(GL_LIGHTING); glPointSize(selected?3.0f:2.0f);
        glBegin(GL_POINTS);
        for (const auto& v:mesh.vertices) {
            const float shade=0.55f+0.45f*std::abs(v.normal.z);
            glColor3f(object.material.diffuse.x*shade,object.material.diffuse.y*shade,object.material.diffuse.z*shade);
            glVertex3f(v.position.x,v.position.y,v.position.z);
        }
        glEnd();
    } else {
        glPolygonMode(GL_FRONT_AND_BACK,object.renderMode==RenderMode::Wireframe?GL_LINE:GL_FILL);
        glBegin(GL_TRIANGLES);
        for (std::uint32_t index:mesh.indices) {
            const Vertex& v=mesh.vertices[index];
            glNormal3f(v.normal.x,v.normal.y,v.normal.z);
            glTexCoord2f(v.uv.x,v.uv.y);
            glVertex3f(v.position.x,v.position.y,v.position.z);
        }
        glEnd(); glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
    }
    glDisable(GL_TEXTURE_2D);
    if (selected) { drawBounds(mesh.bounds); drawGizmo(std::max(0.7f,mesh.bounds.diagonal()*0.25f)); }
    glPopMatrix();
}
void Renderer::text(float x,float y,const std::string& value,void* font) const {
    glRasterPos2f(x,y);
    glutBitmapString(font?font:GLUT_BITMAP_8_BY_13,reinterpret_cast<const unsigned char*>(value.c_str()));
}
void Renderer::drawOverlay(const Scene& scene,const Camera& camera,const RenderState& state) const {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); gluOrtho2D(0,width_,0,height_);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);

    auto rectTop=[&](float x,float y,float width,float height) {
        const float bottom=static_cast<float>(height_)-y-height;
        glBegin(GL_QUADS);
        glVertex2f(x,bottom); glVertex2f(x+width,bottom);
        glVertex2f(x+width,bottom+height); glVertex2f(x,bottom+height);
        glEnd();
    };
    auto outlineTop=[&](float x,float y,float width,float height) {
        const float bottom=static_cast<float>(height_)-y-height;
        glBegin(GL_LINE_LOOP);
        glVertex2f(x,bottom); glVertex2f(x+width,bottom);
        glVertex2f(x+width,bottom+height); glVertex2f(x,bottom+height);
        glEnd();
    };
    auto textTop=[&](float x,float y,const std::string& value,void* font=nullptr) {
        text(x,static_cast<float>(height_)-y,value,font);
    };

    glColor4f(0.035f,0.052f,0.082f,0.97f);
    rectTop(0,0,static_cast<float>(width_),94);
    glColor4f(0.055f,0.075f,0.112f,0.97f);
    rectTop(static_cast<float>(width_-214),104,206,static_cast<float>(height_-116));
    glColor4f(0.025f,0.038f,0.062f,0.95f);
    rectTop(0,static_cast<float>(height_-34),static_cast<float>(width_),34);

    glColor3f(0.38f,0.80f,1.0f);
    textTop(20,36,"SHINING",GLUT_BITMAP_HELVETICA_18);
    glColor3f(0.94f,0.96f,1.0f);
    textTop(20,59,"3D STUDIO",GLUT_BITMAP_HELVETICA_18);
    glColor3f(0.42f,0.48f,0.59f);
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    glVertex2f(194,height_-13); glVertex2f(194,height_-81);
    glEnd();

    const auto* selected=scene.selected();
    auto active=[&](UiAction action) {
        switch (action) {
            case UiAction::Translate:return state.editMode==EditMode::Translate;
            case UiAction::Rotate:return state.editMode==EditMode::Rotate;
            case UiAction::Scale:return state.editMode==EditMode::Scale;
            case UiAction::AxisX:return state.activeAxis==0;
            case UiAction::AxisY:return state.activeAxis==1;
            case UiAction::AxisZ:return state.activeAxis==2;
            case UiAction::Lighting:return state.lighting;
            case UiAction::Texture:return selected&&selected->textureEnabled;
            case UiAction::Help:return state.showHelp;
            default:return false;
        }
    };
    for (const auto& button:uiButtons(width_)) {
        const bool isActive=active(button.action);
        const auto base=paletteColor(button.palette,isActive);
        glColor4f(base[0],base[1],base[2],isActive?0.98f:0.78f);
        rectTop(static_cast<float>(button.x),static_cast<float>(button.y),
                static_cast<float>(button.width),static_cast<float>(button.height));
        const auto accent=paletteColor(button.palette,true);
        glColor3f(accent[0],accent[1],accent[2]);
        rectTop(static_cast<float>(button.x),static_cast<float>(button.y),
                static_cast<float>(button.width),4.0f);
        glColor3f(isActive?0.92f:0.42f,isActive?0.96f:0.52f,isActive?1.0f:0.66f);
        outlineTop(static_cast<float>(button.x),static_cast<float>(button.y),
                   static_cast<float>(button.width),static_cast<float>(button.height));
        const auto* raw=reinterpret_cast<const unsigned char*>(button.label);
        const int labelWidth=glutBitmapLength(GLUT_BITMAP_HELVETICA_12,raw);
        glColor3f(0.96f,0.97f,1.0f);
        textTop(static_cast<float>(button.x+(button.width-labelWidth)/2),
                static_cast<float>(button.y+31),button.label,GLUT_BITMAP_HELVETICA_12);
    }

    glColor3f(0.54f,0.61f,0.72f);
    textTop(212,88,"ARCHIVO",GLUT_BITMAP_HELVETICA_10);
    textTop(463,88,"INSERTAR",GLUT_BITMAP_HELVETICA_10);
    textTop(705,88,"TRANSFORMAR",GLUT_BITMAP_HELVETICA_10);

    const int sideX=width_-214;
    glColor3f(0.38f,0.80f,1.0f);
    textTop(static_cast<float>(sideX+12),128,"OBJETO ACTIVO",GLUT_BITMAP_HELVETICA_18);
    glColor3f(0.82f,0.87f,0.94f);
    if (selected) {
        textTop(static_cast<float>(sideX+12),151,selected->name);
        std::ostringstream counts;
        counts<<(selected->mesh?selected->mesh->vertices.size():0)<<" vertices | "
              <<(selected->mesh?selected->mesh->faceCount():0)<<" caras";
        glColor3f(0.56f,0.66f,0.78f);
        textTop(static_cast<float>(sideX+12),169,counts.str());
    } else {
        textTop(static_cast<float>(sideX+12),153,"Ningun objeto seleccionado");
    }
    glColor3f(0.55f,0.63f,0.75f);
    textTop(static_cast<float>(sideX+12),286,"EDITAR",GLUT_BITMAP_HELVETICA_10);
    textTop(static_cast<float>(sideX+12),386,"APARIENCIA",GLUT_BITMAP_HELVETICA_10);
    textTop(static_cast<float>(sideX+12),452,"RECONSTRUCCION POR ZONAS",
            GLUT_BITMAP_HELVETICA_10);

    if (state.showHelp) {
        glColor4f(0.035f,0.052f,0.082f,0.93f);
        rectTop(18,112,370,226);
        glColor3f(0.28f,0.70f,0.96f);
        rectTop(18,112,370,5);
        glColor3f(0.92f,0.95f,1.0f);
        textTop(34,140,"ATAJOS Y NAVEGACION",GLUT_BITMAP_HELVETICA_18);
        glColor3f(0.72f,0.80f,0.91f);
        const std::vector<std::string> lines={
            "Clic selecciona | Arrastrar rota la camara",
            "Rueda acerca | W/A/D/Q/E desplaza la vista",
            "G/R/S transforma | X/Y/Z elige eje | +/- aplica",
            "M cambia Solido/Wireframe/Puntos | U voltea",
            "F5/F6/F7 booleanas | F8 detalle regional",
            "Todos los comandos tambien estan en botones"
        };
        float y=166; for (const auto& line:lines) { textTop(34,y,line); y+=25; }
    }

    glColor3f(0.75f,0.82f,0.91f);
    const std::string status=state.status.empty()
        ?"Listo | Seleccione una herramienta visual o use un atajo"
        :state.status;
    textTop(18,static_cast<float>(height_-12),status,GLUT_BITMAP_HELVETICA_12);
    const char* modes[]={"MOVER","ROTAR","ESCALAR"};
    const char axes[]={'X','Y','Z'};
    textTop(static_cast<float>(std::max(20,width_-480)),static_cast<float>(height_-12),
            std::string("Modo: ")+modes[static_cast<int>(state.editMode)]+
            " | Eje: "+axes[state.activeAxis],GLUT_BITMAP_HELVETICA_12);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    (void)camera;
}
void Renderer::draw(const Scene& scene,const Camera& camera,const RenderState& state) {
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    setupCamera(camera); setupLighting(state.lighting);
    if (state.showGrid) drawGrid();
    setupLighting(state.lighting);
    glPushMatrix(); drawGizmo(1.4f); glPopMatrix();
    setupLighting(state.lighting);
    for (const auto& object:scene.objects()) drawObject(object,object.id==scene.selectedId());
    drawOverlay(scene,camera,state);
}

} // namespace scan3d
