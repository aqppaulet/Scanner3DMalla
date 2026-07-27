#include "scan3d/Renderer.hpp"

#include <GL/freeglut.h>

#include <array>
#include <iomanip>
#include <sstream>

namespace scan3d {

void Renderer::initialize() {
    glClearColor(0.035f,0.045f,0.065f,1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);
#ifdef GL_MULTISAMPLE
    glEnable(GL_MULTISAMPLE);
#endif
    glShadeModel(GL_SMOOTH);
}
void Renderer::resize(int width,int height) {
    width_=width; height_=std::max(1,height);
    glViewport(0,0,width_,height_);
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
    glColor4f(0.025f,0.035f,0.055f,0.9f);
    glBegin(GL_QUADS); glVertex2f(12,height_-12); glVertex2f(390,height_-12); glVertex2f(390,height_-196); glVertex2f(12,height_-196); glEnd();
    glDisable(GL_BLEND); glColor3f(0.85f,0.9f,1.0f);
    text(26,height_-36,"SHINING 3D STUDIO",GLUT_BITMAP_HELVETICA_18);
    std::ostringstream info;
    info<<"Objetos: "<<scene.count()<<" | Luz: "<<(state.lighting?"ON":"OFF");
    text(26,height_-58,info.str());
    if (const auto* o=scene.selected()) {
        text(26,height_-80,"Seleccion: #"+std::to_string(o->id)+" "+o->name);
        text(26,height_-100,"Vertices: "+std::to_string(o->mesh?o->mesh->vertices.size():0)+
             " | Caras: "+std::to_string(o->mesh?o->mesh->faceCount():0));
        text(26,height_-120,"Formato: "+(o->mesh?o->mesh->format:"-"));
        text(26,height_-140,"Vista: "+renderModeName(o->renderMode)+
             " | Textura: "+(o->textureEnabled?"ON":"OFF"));
    }
    const char* modes[]={"Traslacion","Rotacion","Escala"};
    const char axes[]={'X','Y','Z'};
    text(26,height_-164,std::string("Edicion: ")+modes[static_cast<int>(state.editMode)]+
         " | Eje: "+axes[state.activeAxis]);
    if (!state.status.empty()) { glColor3f(1.0f,0.78f,0.28f); text(26,height_-184,state.status); }
    if (state.showHelp) {
        glColor4f(0.025f,0.035f,0.055f,0.86f); glEnable(GL_BLEND);
        glBegin(GL_QUADS); glVertex2f(width_-385,height_-12); glVertex2f(width_-12,height_-12);
        glVertex2f(width_-12,height_-226); glVertex2f(width_-385,height_-226); glEnd(); glDisable(GL_BLEND);
        glColor3f(0.78f,0.84f,0.94f);
        const std::vector<std::string> lines={
            "H ayuda | Clic seleccion | Arrastre mira",
            "WASD/QE camara | Rueda zoom | Tab seleccion",
            "1 cubo | 2 esfera | 3 cilindro | O cargar",
            "G/R/S modo | X/Y/Z eje | +/- aplicar",
            "V duplicar | Supr borrar | M vista",
            "C material | N textura | L iluminacion",
            "F2 guardar | F3 cargar | F4 exportar",
            "F5 union | F6 interseccion | F7 diferencia",
            "F8 reconstruir ASC | Espacio animacion",
            "Menu completo: clic derecho"
        };
        float y=height_-36; for (const auto& line:lines) { text(width_-370,y,line); y-=19; }
    }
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
