#include "scan3d/ModelIO.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <tuple>
#include <unordered_map>

namespace scan3d {
namespace {

std::string lower(std::string s) {
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    return s;
}

struct ObjKey {
    int v=-1, t=-1, n=-1;
    bool operator==(const ObjKey&) const = default;
};
struct ObjKeyHash {
    std::size_t operator()(const ObjKey& k) const noexcept {
        return (static_cast<std::size_t>(k.v+1)*73856093u) ^
               (static_cast<std::size_t>(k.t+1)*19349663u) ^
               (static_cast<std::size_t>(k.n+1)*83492791u);
    }
};

int objIndex(int index, std::size_t size) {
    if (index>0) return index-1;
    if (index<0) return static_cast<int>(size)+index;
    return -1;
}

ObjKey parseObjKey(const std::string& text, std::size_t vs, std::size_t ts, std::size_t ns) {
    ObjKey out;
    std::array<std::string,3> part;
    std::size_t begin=0;
    for (int i=0;i<3;++i) {
        const auto slash=text.find('/',begin);
        part[i]=text.substr(begin,slash==std::string::npos?slash:slash-begin);
        if (slash==std::string::npos) break;
        begin=slash+1;
    }
    if (!part[0].empty()) out.v=objIndex(std::stoi(part[0]),vs);
    if (!part[1].empty()) out.t=objIndex(std::stoi(part[1]),ts);
    if (!part[2].empty()) out.n=objIndex(std::stoi(part[2]),ns);
    return out;
}

template<typename T>
bool readBinary(std::istream& in,T& value) {
    return static_cast<bool>(in.read(reinterpret_cast<char*>(&value),sizeof(T)));
}

} // namespace

MeshPtr ModelIO::load(const std::filesystem::path& path, std::string& error,
                      const LoadOptions& options) {
    error.clear();
    if (!std::filesystem::exists(path)) {
        error="El archivo no existe: "+path.string();
        return {};
    }
    const std::string ext=lower(path.extension().string());
    try {
        if (ext==".asc" || ext==".xyz" || ext==".pts") return loadASC(path,error,options);
        if (ext==".obj") return loadOBJ(path,error);
        if (ext==".ply") return loadPLY(path,error);
        if (ext==".stl") return loadSTL(path,error);
        error="Formato no soportado: "+ext+" (use ASC/XYZ/OBJ/PLY/STL)";
    } catch (const std::exception& e) {
        error=std::string("Error al leer ")+path.string()+": "+e.what();
    }
    return {};
}

MeshPtr ModelIO::loadASC(const std::filesystem::path& path, std::string& error,
                         const LoadOptions& options) {
    std::ifstream in(path);
    if (!in) { error="No se pudo abrir el archivo ASC."; return {}; }
    auto mesh=std::make_shared<Mesh>();
    mesh->primitive=PrimitiveType::Points; mesh->format="ASC XYZ+NORMAL";
    mesh->sourcePath=path.string();

    std::size_t stride=1;
    if (options.maxPointCount>0) {
        std::error_code ec;
        const auto bytes=std::filesystem::file_size(path,ec);
        if (!ec) {
            const std::size_t estimated=static_cast<std::size_t>(bytes/52u);
            stride=std::max<std::size_t>(1,(estimated+options.maxPointCount-1)/options.maxPointCount);
        }
    }
    std::size_t lineNo=0;
    while (in) {
        Vertex v;
        if (!(in>>v.position.x>>v.position.y>>v.position.z)) break;
        if (!(in>>v.normal.x>>v.normal.y>>v.normal.z)) v.normal={0,1,0};
        if ((lineNo++%stride)!=0) continue;
        v.normal=normalize(v.normal);
        mesh->vertices.push_back(v);
        if (options.maxPointCount>0 && mesh->vertices.size()>=options.maxPointCount) break;
    }
    if (mesh->vertices.empty()) { error="El ASC no contiene puntos válidos."; return {}; }
    mesh->updateBounds(); mesh->generatePlanarUVs();
    return mesh;
}

MeshPtr ModelIO::loadOBJ(const std::filesystem::path& path, std::string& error) {
    std::ifstream in(path);
    if (!in) { error="No se pudo abrir el OBJ."; return {}; }
    std::vector<Vec3> positions,normals;
    std::vector<Vec2> uvs;
    auto mesh=std::make_shared<Mesh>();
    mesh->format="OBJ"; mesh->sourcePath=path.string();
    std::unordered_map<ObjKey,std::uint32_t,ObjKeyHash> remap;
    std::string line;
    while (std::getline(in,line)) {
        std::istringstream ss(line);
        std::string tag; ss>>tag;
        if (tag=="v") { Vec3 v; if (ss>>v.x>>v.y>>v.z) positions.push_back(v); }
        else if (tag=="vn") { Vec3 n; if (ss>>n.x>>n.y>>n.z) normals.push_back(normalize(n)); }
        else if (tag=="vt") { Vec2 t; if (ss>>t.x>>t.y) uvs.push_back(t); }
        else if (tag=="f") {
            std::vector<std::uint32_t> face;
            std::string token;
            while (ss>>token) {
                ObjKey key=parseObjKey(token,positions.size(),uvs.size(),normals.size());
                if (key.v<0 || static_cast<std::size_t>(key.v)>=positions.size()) continue;
                auto [it,inserted]=remap.try_emplace(key,static_cast<std::uint32_t>(mesh->vertices.size()));
                if (inserted) {
                    Vertex v; v.position=positions[static_cast<std::size_t>(key.v)];
                    if (key.t>=0 && static_cast<std::size_t>(key.t)<uvs.size()) v.uv=uvs[static_cast<std::size_t>(key.t)];
                    if (key.n>=0 && static_cast<std::size_t>(key.n)<normals.size()) v.normal=normals[static_cast<std::size_t>(key.n)];
                    mesh->vertices.push_back(v);
                }
                face.push_back(it->second);
            }
            for (std::size_t i=1;i+1<face.size();++i)
                mesh->indices.insert(mesh->indices.end(),{face[0],face[i],face[i+1]});
        }
    }
    if (mesh->vertices.empty()) { error="El OBJ no contiene vértices."; return {}; }
    mesh->primitive=mesh->indices.empty()?PrimitiveType::Points:PrimitiveType::Triangles;
    mesh->updateBounds();
    if (mesh->primitive==PrimitiveType::Triangles && normals.empty()) mesh->recomputeNormals();
    if (uvs.empty()) mesh->generatePlanarUVs();
    return mesh;
}

MeshPtr ModelIO::loadPLY(const std::filesystem::path& path, std::string& error) {
    std::ifstream in(path,std::ios::binary);
    if (!in) { error="No se pudo abrir el PLY."; return {}; }
    std::string line,format;
    std::size_t vertexCount=0,faceCount=0;
    std::vector<std::string> properties;
    bool inVertex=false;
    if (!std::getline(in,line)) { error="Cabecera PLY inválida."; return {}; }
    if (!line.empty()&&line.back()=='\r') line.pop_back();
    if (line!="ply") { error="Cabecera PLY inválida."; return {}; }
    while (std::getline(in,line)) {
        std::istringstream ss(line); std::string a,b; ss>>a;
        if (a=="format") ss>>format;
        else if (a=="element") {
            ss>>b;
            if (b=="vertex") { ss>>vertexCount; inVertex=true; }
            else if (b=="face") { ss>>faceCount; inVertex=false; }
            else inVertex=false;
        } else if (a=="property" && inVertex) {
            std::string type,name; ss>>type>>name; properties.push_back(name);
        } else if (a=="end_header") break;
    }
    if (format!="ascii") {
        error="Este editor admite PLY ASCII. Exporte el PLY binario como ASCII.";
        return {};
    }
    auto mesh=std::make_shared<Mesh>();
    mesh->format="PLY ASCII"; mesh->sourcePath=path.string();
    mesh->vertices.reserve(vertexCount);
    for (std::size_t i=0;i<vertexCount && std::getline(in,line);++i) {
        std::istringstream ss(line); std::vector<float> values; float v=0;
        while (ss>>v) values.push_back(v);
        Vertex out;
        for (std::size_t j=0;j<properties.size() && j<values.size();++j) {
            const auto& p=properties[j];
            if (p=="x") out.position.x=values[j]; else if (p=="y") out.position.y=values[j];
            else if (p=="z") out.position.z=values[j]; else if (p=="nx") out.normal.x=values[j];
            else if (p=="ny") out.normal.y=values[j]; else if (p=="nz") out.normal.z=values[j];
            else if (p=="u" || p=="s") out.uv.x=values[j]; else if (p=="v" || p=="t") out.uv.y=values[j];
        }
        mesh->vertices.push_back(out);
    }
    for (std::size_t i=0;i<faceCount && std::getline(in,line);++i) {
        std::istringstream ss(line); int count=0; ss>>count;
        std::vector<std::uint32_t> f(static_cast<std::size_t>(std::max(0,count)));
        for (auto& index:f) ss>>index;
        for (std::size_t j=1;j+1<f.size();++j)
            mesh->indices.insert(mesh->indices.end(),{f[0],f[j],f[j+1]});
    }
    if (mesh->vertices.empty()) { error="El PLY no contiene vértices."; return {}; }
    mesh->primitive=mesh->indices.empty()?PrimitiveType::Points:PrimitiveType::Triangles;
    mesh->updateBounds();
    if (mesh->primitive==PrimitiveType::Triangles) mesh->recomputeNormals();
    mesh->generatePlanarUVs();
    return mesh;
}

MeshPtr ModelIO::loadSTL(const std::filesystem::path& path, std::string& error) {
    std::ifstream probe(path,std::ios::binary);
    if (!probe) { error="No se pudo abrir el STL."; return {}; }
    std::array<char,80> header{};
    probe.read(header.data(),header.size());
    std::uint32_t count=0; readBinary(probe,count);
    std::error_code ec;
    const auto size=std::filesystem::file_size(path,ec);
    const bool binary=!ec && size==84ull+static_cast<std::uint64_t>(count)*50ull;
    probe.close();

    auto mesh=std::make_shared<Mesh>();
    mesh->format=binary?"STL BINARIO":"STL ASCII"; mesh->sourcePath=path.string();
    if (binary) {
        std::ifstream in(path,std::ios::binary);
        in.seekg(80); readBinary(in,count);
        mesh->vertices.reserve(static_cast<std::size_t>(count)*3);
        mesh->indices.reserve(static_cast<std::size_t>(count)*3);
        for (std::uint32_t i=0;i<count;++i) {
            Vec3 n; std::array<Vec3,3> p; std::uint16_t attr=0;
            if (!readBinary(in,n)) break;
            for (auto& v:p) readBinary(in,v);
            readBinary(in,attr);
            n=normalize(n);
            for (auto v:p) {
                mesh->indices.push_back(static_cast<std::uint32_t>(mesh->vertices.size()));
                mesh->vertices.push_back({v,n,{}});
            }
        }
    } else {
        std::ifstream in(path); std::string word; Vec3 n{0,1,0};
        while (in>>word) {
            if (word=="normal") in>>n.x>>n.y>>n.z;
            else if (word=="vertex") {
                Vertex v; in>>v.position.x>>v.position.y>>v.position.z; v.normal=normalize(n);
                mesh->indices.push_back(static_cast<std::uint32_t>(mesh->vertices.size()));
                mesh->vertices.push_back(v);
            }
        }
    }
    if (mesh->vertices.empty()) { error="El STL no contiene triángulos."; return {}; }
    mesh->updateBounds(); mesh->generatePlanarUVs();
    return mesh;
}

bool ModelIO::saveOBJ(const Mesh& mesh, const std::filesystem::path& path,
                      std::string& error, const Mat4& transform) {
    std::ofstream out(path);
    if (!out) { error="No se pudo crear el OBJ: "+path.string(); return false; }
    out<<"# Shining3DStudio OBJ\n";
    out<<std::setprecision(8);
    for (const auto& v:mesh.vertices) {
        Vec3 p=transformPoint(transform,v.position);
        out<<"v "<<p.x<<' '<<p.y<<' '<<p.z<<'\n';
    }
    for (const auto& v:mesh.vertices) out<<"vt "<<v.uv.x<<' '<<v.uv.y<<'\n';
    for (const auto& v:mesh.vertices) {
        Vec3 n=normalize(transformVector(transform,v.normal));
        out<<"vn "<<n.x<<' '<<n.y<<' '<<n.z<<'\n';
    }
    if (mesh.primitive==PrimitiveType::Triangles) {
        for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
            out<<"f";
            for (int j=0;j<3;++j) {
                const auto index=mesh.indices[i+static_cast<std::size_t>(j)]+1;
                out<<' '<<index<<'/'<<index<<'/'<<index;
            }
            out<<'\n';
        }
    } else {
        for (std::size_t i=0;i<mesh.vertices.size();++i) out<<"p "<<i+1<<'\n';
    }
    if (!out) { error="Error al escribir el OBJ."; return false; }
    error.clear(); return true;
}

bool ModelIO::savePLY(const Mesh& mesh, const std::filesystem::path& path,
                      std::string& error, const Mat4& transform) {
    std::ofstream out(path);
    if (!out) { error="No se pudo crear el PLY: "+path.string(); return false; }
    out<<"ply\nformat ascii 1.0\ncomment Generado por Shining3DStudio\n";
    out<<"element vertex "<<mesh.vertices.size()<<"\n";
    out<<"property float x\nproperty float y\nproperty float z\n";
    out<<"property float nx\nproperty float ny\nproperty float nz\n";
    out<<"property float u\nproperty float v\n";
    out<<"element face "<<mesh.faceCount()<<"\nproperty list uchar int vertex_indices\nend_header\n";
    out<<std::setprecision(8);
    for (const auto& v:mesh.vertices) {
        const Vec3 p=transformPoint(transform,v.position);
        const Vec3 n=normalize(transformVector(transform,v.normal));
        out<<p.x<<' '<<p.y<<' '<<p.z<<' '<<n.x<<' '<<n.y<<' '<<n.z<<' '<<v.uv.x<<' '<<v.uv.y<<'\n';
    }
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3)
        out<<"3 "<<mesh.indices[i]<<' '<<mesh.indices[i+1]<<' '<<mesh.indices[i+2]<<'\n';
    if (!out) { error="Error al escribir el PLY."; return false; }
    error.clear(); return true;
}

} // namespace scan3d
