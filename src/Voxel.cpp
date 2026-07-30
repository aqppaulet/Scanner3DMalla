#include "scan3d/Voxel.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <queue>
#include <regex>
#include <sstream>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace scan3d {
namespace {

struct IVec3 {
    int x=0,y=0,z=0;
    bool operator==(const IVec3&) const = default;
};
struct IVec3Hash {
    std::size_t operator()(const IVec3& p) const noexcept {
        const auto x=static_cast<std::uint32_t>(p.x);
        const auto y=static_cast<std::uint32_t>(p.y);
        const auto z=static_cast<std::uint32_t>(p.z);
        return static_cast<std::size_t>((x*73856093u)^(y*19349663u)^(z*83492791u));
    }
};
struct Accumulator {
    Vec3 position{};
    Vec3 normal{};
    std::uint32_t count=0;
};

struct WeldAccumulator {
    Vec3 position{};
    Vec3 normal{};
    std::uint32_t count=0;
    int lastCapture=-1;
    int scanSupport=0;
};

struct TriangleKey {
    std::array<std::uint32_t,3> index{};
    bool operator==(const TriangleKey&) const = default;
};

struct TriangleKeyHash {
    std::size_t operator()(const TriangleKey& key) const noexcept {
        return static_cast<std::size_t>(
            (key.index[0]*73856093u)^(key.index[1]*19349663u)^(key.index[2]*83492791u));
    }
};

class DisjointSet {
public:
    explicit DisjointSet(std::size_t size):parent_(size),rank_(size,0) {
        for (std::size_t i=0;i<size;++i) parent_[i]=static_cast<std::uint32_t>(i);
    }

    std::uint32_t find(std::uint32_t value) {
        auto& parent=parent_[value];
        if (parent!=value) parent=find(parent);
        return parent;
    }

    void unite(std::uint32_t a,std::uint32_t b) {
        a=find(a); b=find(b);
        if (a==b) return;
        if (rank_[a]<rank_[b]) std::swap(a,b);
        parent_[b]=a;
        if (rank_[a]==rank_[b]) ++rank_[a];
    }

private:
    std::vector<std::uint32_t> parent_;
    std::vector<std::uint8_t> rank_;
};

using RegistrationMap=std::unordered_map<int,Mat4>;

bool loadRegistrationFile(const std::filesystem::path& file,
                          RegistrationMap& transforms,std::string& error) {
    transforms.clear();
    if (file.empty()) return true;
    std::ifstream in(file);
    if (!in) {
        error="No se pudo abrir el registro de capturas: "+file.string();
        return false;
    }
    std::string line;
    std::size_t lineNumber=0;
    while (std::getline(in,line)) {
        ++lineNumber;
        const auto first=line.find_first_not_of(" \t\r\n");
        if (first==std::string::npos || line[first]=='#') continue;
        std::istringstream values(line);
        int scan=0;
        Mat4 matrix;
        if (!(values>>scan)) {
            error="Identificador inválido en el registro, línea "+std::to_string(lineNumber);
            return false;
        }
        for (int row=0;row<4;++row) for (int col=0;col<4;++col) {
            double value=0.0;
            if (!(values>>value)) {
                error="Matriz incompleta en el registro, línea "+std::to_string(lineNumber);
                return false;
            }
            matrix.at(row,col)=static_cast<float>(value);
        }
        transforms[scan]=matrix;
    }
    if (transforms.empty()) {
        error="El archivo de registro no contiene matrices.";
        return false;
    }
    return true;
}

int scanNumber(const std::filesystem::path& file) {
    static const std::regex pattern(R"(scan_(\d+))",std::regex::icase);
    std::smatch match;
    const std::string name=file.stem().string();
    if (!std::regex_search(name,match,pattern)) return -1;
    try { return std::stoi(match[1].str()); }
    catch (...) { return -1; }
}

std::size_t headerInteger(std::string_view header,std::string_view key) {
    const auto keyPosition=header.find(key);
    if (keyPosition==std::string_view::npos) return std::numeric_limits<std::size_t>::max();
    const char* begin=header.data()+keyPosition+key.size();
    const char* end=header.data()+header.size();
    while (begin<end && static_cast<unsigned char>(*begin)<=static_cast<unsigned char>(' ')) ++begin;
    std::size_t value=0;
    const auto result=std::from_chars(begin,end,value);
    return result.ec==std::errc{}?value:std::numeric_limits<std::size_t>::max();
}

template<class T>
bool readBinary(const std::string& data,std::size_t offset,T& value) {
    if (offset>data.size() || data.size()-offset<sizeof(T)) return false;
    std::memcpy(&value,data.data()+offset,sizeof(T));
    return true;
}

std::uint64_t pixelKey(std::int32_t row,std::int32_t column) {
    return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(row))<<32) |
           static_cast<std::uint32_t>(column);
}

bool nextFloat(const char*& cursor,const char* end,float& value) {
    while (cursor<end && static_cast<unsigned char>(*cursor)<=static_cast<unsigned char>(' ')) ++cursor;
    if (cursor>=end) return false;
    const auto result=std::from_chars(cursor,end,value,std::chars_format::general);
    if (result.ec!=std::errc{}) return false;
    cursor=result.ptr;
    return true;
}

constexpr IVec3 kDirections[6]={{-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}};
constexpr int kFaceCorners[6][4]={
    {0,4,6,2},{1,3,7,5},{0,1,5,4},{2,6,7,3},{0,2,3,1},{4,5,7,6}
};
constexpr int kCornerOffset[8][3]={
    {0,0,0},{1,0,0},{0,1,0},{1,1,0},{0,0,1},{1,0,1},{0,1,1},{1,1,1}
};

MeshPtr surfaceFromSet(const std::unordered_set<IVec3,IVec3Hash>& occupied,
                       float voxelSize, Vec3 origin={}) {
    auto mesh=std::make_shared<Mesh>();
    mesh->format="VOXEL_SURFACE";
    std::unordered_map<IVec3,std::uint32_t,IVec3Hash> corners;
    corners.reserve(occupied.size()*2);
    auto cornerIndex=[&](IVec3 c)->std::uint32_t {
        auto [it,inserted]=corners.try_emplace(c,static_cast<std::uint32_t>(mesh->vertices.size()));
        if (inserted) {
            Vec3 p=origin+Vec3{static_cast<float>(c.x),static_cast<float>(c.y),static_cast<float>(c.z)}*voxelSize;
            mesh->vertices.push_back({p});
        }
        return it->second;
    };
    for (const auto& v:occupied) {
        for (int face=0;face<6;++face) {
            const IVec3 neighbor{v.x+kDirections[face].x,v.y+kDirections[face].y,v.z+kDirections[face].z};
            if (occupied.contains(neighbor)) continue;
            std::array<std::uint32_t,4> idx{};
            for (int c=0;c<4;++c) {
                const int ci=kFaceCorners[face][c];
                idx[static_cast<std::size_t>(c)]=cornerIndex({
                    v.x+kCornerOffset[ci][0],v.y+kCornerOffset[ci][1],v.z+kCornerOffset[ci][2]});
            }
            mesh->indices.insert(mesh->indices.end(),{idx[0],idx[1],idx[2],idx[0],idx[2],idx[3]});
        }
    }
    mesh->updateBounds(); mesh->recomputeNormals(); mesh->generatePlanarUVs();
    return mesh;
}

std::size_t flat(int x,int y,int z,int nx,int ny) {
    return static_cast<std::size_t>((z*ny+y)*nx+x);
}

struct BoolGrid {
    int nx=0,ny=0,nz=0;
    Vec3 origin{};
    float cell=1.0f;
    std::vector<std::uint8_t> solid;
};

BoolGrid voxelizeSolid(const SceneObject& object, Vec3 origin, int nx,int ny,int nz,float cell) {
    BoolGrid g{nx,ny,nz,origin,cell,std::vector<std::uint8_t>(static_cast<std::size_t>(nx*ny*nz),0)};
    std::vector<std::uint8_t> shell(g.solid.size(),0);
    if (!object.mesh || object.mesh->primitive!=PrimitiveType::Triangles) return g;
    const Mat4 model=object.modelMatrix();
    const auto& mesh=*object.mesh;
    auto mark=[&](Vec3 p) {
        const int x=static_cast<int>(std::floor((p.x-origin.x)/cell));
        const int y=static_cast<int>(std::floor((p.y-origin.y)/cell));
        const int z=static_cast<int>(std::floor((p.z-origin.z)/cell));
        if (x>=0&&x<nx&&y>=0&&y<ny&&z>=0&&z<nz) shell[flat(x,y,z,nx,ny)]=1;
    };
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        const Vec3 a=transformPoint(model,mesh.vertices[mesh.indices[i]].position);
        const Vec3 b=transformPoint(model,mesh.vertices[mesh.indices[i+1]].position);
        const Vec3 c=transformPoint(model,mesh.vertices[mesh.indices[i+2]].position);
        const int steps=std::clamp(static_cast<int>(std::ceil(std::max({length(b-a),length(c-a),length(c-b)})/(cell*0.65f))),1,96);
        for (int u=0;u<=steps;++u) for (int v=0;v<=steps-u;++v) {
            const float fu=static_cast<float>(u)/steps, fv=static_cast<float>(v)/steps;
            mark(a*(1.0f-fu-fv)+b*fu+c*fv);
        }
    }
    auto closed=shell;
    for (int z=1;z<nz-1;++z) for (int y=1;y<ny-1;++y) for (int x=1;x<nx-1;++x) {
        if (!shell[flat(x,y,z,nx,ny)]) continue;
        for (const auto& d:kDirections) closed[flat(x+d.x,y+d.y,z+d.z,nx,ny)]=1;
    }
    shell.swap(closed);

    std::vector<std::uint8_t> exterior(g.solid.size(),0);
    std::queue<IVec3> queue;
    auto enqueue=[&](int x,int y,int z) {
        const auto i=flat(x,y,z,nx,ny);
        if (!shell[i]&&!exterior[i]) { exterior[i]=1; queue.push({x,y,z}); }
    };
    for (int z=0;z<nz;++z) for (int y=0;y<ny;++y) { enqueue(0,y,z); enqueue(nx-1,y,z); }
    for (int z=0;z<nz;++z) for (int x=0;x<nx;++x) { enqueue(x,0,z); enqueue(x,ny-1,z); }
    for (int y=0;y<ny;++y) for (int x=0;x<nx;++x) { enqueue(x,y,0); enqueue(x,y,nz-1); }
    while (!queue.empty()) {
        const auto p=queue.front(); queue.pop();
        for (const auto& d:kDirections) {
            const int x=p.x+d.x,y=p.y+d.y,z=p.z+d.z;
            if (x>=0&&x<nx&&y>=0&&y<ny&&z>=0&&z<nz) enqueue(x,y,z);
        }
    }
    for (std::size_t i=0;i<g.solid.size();++i) g.solid[i]=static_cast<std::uint8_t>(shell[i]||!exterior[i]);
    return g;
}

void compactReferencedVertices(Mesh& mesh,std::vector<int>* captureByVertex=nullptr) {
    std::vector<std::uint32_t> remap(mesh.vertices.size(),
                                     std::numeric_limits<std::uint32_t>::max());
    std::vector<Vertex> compact;
    compact.reserve(mesh.vertices.size());
    std::vector<int> compactCaptures;
    if (captureByVertex) compactCaptures.reserve(mesh.vertices.size());
    for (auto& index:mesh.indices) {
        auto& mapped=remap[index];
        if (mapped==std::numeric_limits<std::uint32_t>::max()) {
            mapped=static_cast<std::uint32_t>(compact.size());
            compact.push_back(mesh.vertices[index]);
            if (captureByVertex) compactCaptures.push_back((*captureByVertex)[index]);
        }
        index=mapped;
    }
    mesh.vertices.swap(compact);
    if (captureByVertex) captureByVertex->swap(compactCaptures);
}

struct DetailRegionContext {
    bool enabled=false;
    Vec3 center{};
    Mat4 rotation=Mat4::identity();
    float thresholdY=0.0f;

    bool contains(Vec3 position) const {
        if (!enabled) return false;
        return transformVector(rotation,position-center).y>=thresholdY;
    }
};

DetailRegionContext makeDetailRegion(const Mesh& mesh,
                                     const OrderedReconstructionOptions& options) {
    DetailRegionContext region;
    if (!options.detailRegionEnabled||!mesh.bounds.valid()) return region;
    region.enabled=true;
    region.center=mesh.bounds.center();
    region.rotation=Mat4::rotationX(options.rotateXDegrees);
    AABB oriented;
    for (int i=0;i<8;++i) {
        const Vec3 corner{
            (i&1)?mesh.bounds.upper.x:mesh.bounds.lower.x,
            (i&2)?mesh.bounds.upper.y:mesh.bounds.lower.y,
            (i&4)?mesh.bounds.upper.z:mesh.bounds.lower.z
        };
        oriented.expand(transformVector(region.rotation,corner-region.center));
    }
    region.thresholdY=oriented.lower.y+
        oriented.size().y*std::clamp(options.detailTopFraction,0.0f,1.0f);
    return region;
}

void filterRegionalEdges(Mesh& mesh,std::vector<int>& captureByVertex,
                         const OrderedReconstructionOptions& options,
                         const DetailRegionContext& region,
                         ProgressCallback progress) {
    if (!region.enabled) return;
    if (progress) progress("Aplicando triangulación detallada en cabeza y cabello");
    const float bodyLimitSquared=options.maximumEdgeLength*options.maximumEdgeLength;
    const float detailLimitSquared=
        options.detailMaximumEdgeLength*options.detailMaximumEdgeLength;
    std::vector<std::uint32_t> filtered;
    filtered.reserve(mesh.indices.size());
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        const auto a=mesh.indices[i],b=mesh.indices[i+1],c=mesh.indices[i+2];
        const int detailVotes=static_cast<int>(region.contains(mesh.vertices[a].position))+
                              static_cast<int>(region.contains(mesh.vertices[b].position))+
                              static_cast<int>(region.contains(mesh.vertices[c].position));
        const float limitSquared=detailVotes>=2?detailLimitSquared:bodyLimitSquared;
        const Vec3 pa=mesh.vertices[a].position;
        const Vec3 pb=mesh.vertices[b].position;
        const Vec3 pc=mesh.vertices[c].position;
        if (lengthSquared(pb-pa)>limitSquared||
            lengthSquared(pc-pa)>limitSquared||
            lengthSquared(pc-pb)>limitSquared) continue;
        filtered.insert(filtered.end(),{a,b,c});
    }
    mesh.indices.swap(filtered);
    compactReferencedVertices(mesh,&captureByVertex);
}

bool fuseOrderedSurface(Mesh& mesh,const std::vector<int>& captureByVertex,
                        const OrderedReconstructionOptions& options,
                        std::string& error,ProgressCallback progress) {
    if (options.weldDistance<=0.0f) return true;
    if (captureByVertex.size()!=mesh.vertices.size()) {
        error="No coincide la información de captura con los vértices RGE.";
        return false;
    }
    if (progress) progress("Fusionando superficies repetidas de las capturas");

    std::unordered_map<IVec3,std::uint32_t,IVec3Hash> cellMap;
    cellMap.reserve(mesh.vertices.size());
    std::vector<WeldAccumulator> cells;
    cells.reserve(mesh.vertices.size()/2);
    std::vector<std::uint32_t> remap(mesh.vertices.size());
    const float inverse=1.0f/options.weldDistance;
    for (std::size_t i=0;i<mesh.vertices.size();++i) {
        const Vec3 position=mesh.vertices[i].position;
        const IVec3 key{
            static_cast<int>(std::lround(position.x*inverse)),
            static_cast<int>(std::lround(position.y*inverse)),
            static_cast<int>(std::lround(position.z*inverse))
        };
        auto [it,inserted]=cellMap.try_emplace(key,static_cast<std::uint32_t>(cells.size()));
        if (inserted) cells.push_back({});
        const std::uint32_t cellIndex=it->second;
        auto& cell=cells[cellIndex];
        cell.position+=position;
        cell.normal+=mesh.vertices[i].normal;
        ++cell.count;
        if (cell.lastCapture!=captureByVertex[i]) {
            cell.lastCapture=captureByVertex[i];
            ++cell.scanSupport;
        }
        remap[i]=cellIndex;
    }

    std::vector<Vertex> fusedVertices;
    fusedVertices.reserve(cells.size());
    for (const auto& cell:cells) {
        fusedVertices.push_back({
            cell.position/static_cast<float>(cell.count),
            normalize(cell.normal),
            {}
        });
    }

    std::vector<std::uint32_t> fusedIndices;
    fusedIndices.reserve(mesh.indices.size());
    std::unordered_set<TriangleKey,TriangleKeyHash> uniqueFaces;
    uniqueFaces.reserve(mesh.faceCount());
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        std::uint32_t a=remap[mesh.indices[i]];
        std::uint32_t b=remap[mesh.indices[i+1]];
        std::uint32_t c=remap[mesh.indices[i+2]];
        if (a==b||a==c||b==c) continue;
        if (options.minimumScanSupport>1) {
            const int supported=static_cast<int>(cells[a].scanSupport>=options.minimumScanSupport)+
                                static_cast<int>(cells[b].scanSupport>=options.minimumScanSupport)+
                                static_cast<int>(cells[c].scanSupport>=options.minimumScanSupport);
            if (supported<2) continue;
        }
        TriangleKey key{{a,b,c}};
        std::sort(key.index.begin(),key.index.end());
        if (!uniqueFaces.insert(key).second) continue;
        const Vec3 geometric=cross(fusedVertices[b].position-fusedVertices[a].position,
                                   fusedVertices[c].position-fusedVertices[a].position);
        if (lengthSquared(geometric)<1e-12f) continue;
        const Vec3 expected=fusedVertices[a].normal+fusedVertices[b].normal+fusedVertices[c].normal;
        if (dot(geometric,expected)<0.0f) std::swap(b,c);
        fusedIndices.insert(fusedIndices.end(),{a,b,c});
    }
    if (fusedIndices.empty()) {
        error="La fusión eliminó todas las caras; reduzca --min-support o --weld.";
        return false;
    }
    mesh.vertices.swap(fusedVertices);
    mesh.indices.swap(fusedIndices);
    compactReferencedVertices(mesh);
    if (progress) {
        progress("Superficie fusionada: "+std::to_string(mesh.vertices.size())+
                 " vértices, "+std::to_string(mesh.faceCount())+" caras");
    }
    return true;
}

bool filterConnectedComponents(Mesh& mesh,const OrderedReconstructionOptions& options,
                               const DetailRegionContext& region,
                               std::string& error,ProgressCallback progress) {
    if (!options.keepLargestComponent&&options.minimumComponentFaces==0) return true;
    if (progress) progress("Eliminando fragmentos desconectados y ruido");
    DisjointSet components(mesh.vertices.size());
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        components.unite(mesh.indices[i],mesh.indices[i+1]);
        components.unite(mesh.indices[i],mesh.indices[i+2]);
    }
    std::unordered_map<std::uint32_t,std::size_t> faceCounts;
    std::unordered_map<std::uint32_t,bool> detailComponents;
    faceCounts.reserve(mesh.vertices.size()/4);
    detailComponents.reserve(mesh.vertices.size()/4);
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        const std::uint32_t root=components.find(mesh.indices[i]);
        ++faceCounts[root];
        if (region.enabled&&
            (region.contains(mesh.vertices[mesh.indices[i]].position)||
             region.contains(mesh.vertices[mesh.indices[i+1]].position)||
             region.contains(mesh.vertices[mesh.indices[i+2]].position)))
            detailComponents[root]=true;
    }

    std::uint32_t largestRoot=0;
    std::size_t largestCount=0;
    for (const auto& [root,count]:faceCounts)
        if (count>largestCount) { largestRoot=root; largestCount=count; }

    std::vector<std::uint32_t> filtered;
    filtered.reserve(mesh.indices.size());
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        const std::uint32_t root=components.find(mesh.indices[i]);
        const std::size_t minimum=region.enabled&&detailComponents[root]
            ? options.detailMinimumComponentFaces
            : options.minimumComponentFaces;
        const bool keep=options.keepLargestComponent
            ? root==largestRoot
            : faceCounts[root]>=minimum;
        if (keep) filtered.insert(filtered.end(),
                                  {mesh.indices[i],mesh.indices[i+1],mesh.indices[i+2]});
    }
    if (filtered.empty()) {
        error="La limpieza eliminó todos los componentes de la malla.";
        return false;
    }
    mesh.indices.swap(filtered);
    compactReferencedVertices(mesh);
    if (progress) {
        progress("Componente conservado: "+std::to_string(mesh.vertices.size())+
                 " vértices, "+std::to_string(mesh.faceCount())+" caras");
    }
    return true;
}

void fillDetailHoles(Mesh& mesh,const DetailRegionContext& region,int maximumEdges,
                     ProgressCallback progress) {
    if (!region.enabled||maximumEdges<3||mesh.indices.empty()) return;
    maximumEdges=std::clamp(maximumEdges,3,96);
    if (progress) progress("Cerrando huecos pequeños en cabeza y cabello");

    auto edgeKey=[](std::uint32_t a,std::uint32_t b) {
        if (a>b) std::swap(a,b);
        return (static_cast<std::uint64_t>(a)<<32)|b;
    };
    std::unordered_map<std::uint64_t,std::uint8_t> edgeCounts;
    edgeCounts.reserve(mesh.indices.size());
    auto countEdge=[&](std::uint32_t a,std::uint32_t b) {
        auto& count=edgeCounts[edgeKey(a,b)];
        if (count<2) ++count;
    };
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        const auto a=mesh.indices[i],b=mesh.indices[i+1],c=mesh.indices[i+2];
        countEdge(a,b); countEdge(b,c); countEdge(c,a);
    }

    std::vector<std::vector<std::uint32_t>> boundary(mesh.vertices.size());
    for (const auto& [key,count]:edgeCounts) {
        if (count!=1) continue;
        const auto a=static_cast<std::uint32_t>(key>>32);
        const auto b=static_cast<std::uint32_t>(key);
        boundary[a].push_back(b);
        boundary[b].push_back(a);
    }
    std::unordered_set<std::uint64_t> visited;
    visited.reserve(edgeCounts.size()/3);
    std::vector<std::uint32_t> newFaces;
    std::size_t holesFilled=0;
    for (const auto& [initialKey,count]:edgeCounts) {
        if (count!=1||visited.contains(initialKey)) continue;
        const auto start=static_cast<std::uint32_t>(initialKey>>32);
        auto previous=start;
        auto current=static_cast<std::uint32_t>(initialKey);
        std::vector<std::uint32_t> loop{start};
        visited.insert(initialKey);
        bool closed=false;
        while (loop.size()<=static_cast<std::size_t>(maximumEdges)) {
            if (current==start) { closed=true; break; }
            loop.push_back(current);
            if (boundary[current].size()!=2) break;
            const auto next=boundary[current][0]==previous
                ? boundary[current][1]
                : boundary[current][0];
            const auto nextKey=edgeKey(current,next);
            if (visited.contains(nextKey)&&next!=start) break;
            visited.insert(nextKey);
            previous=current;
            current=next;
        }
        if (!closed||loop.size()<3||
            loop.size()>static_cast<std::size_t>(maximumEdges)) continue;
        std::size_t detailCount=0;
        Vec3 center{},normal{};
        for (const auto index:loop) {
            center+=mesh.vertices[index].position;
            normal+=mesh.vertices[index].normal;
            if (region.contains(mesh.vertices[index].position)) ++detailCount;
        }
        if (detailCount*2<loop.size()) continue;
        center=center/static_cast<float>(loop.size());
        normal=normalize(normal);
        const auto centerIndex=static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back({center,normal,{}});
        for (std::size_t i=0;i<loop.size();++i) {
            std::uint32_t a=loop[i];
            std::uint32_t b=loop[(i+1)%loop.size()];
            const Vec3 geometric=cross(mesh.vertices[b].position-mesh.vertices[a].position,
                                       center-mesh.vertices[a].position);
            const Vec3 expected=mesh.vertices[a].normal+mesh.vertices[b].normal+normal;
            if (dot(geometric,expected)<0.0f) std::swap(a,b);
            newFaces.insert(newFaces.end(),{a,b,centerIndex});
        }
        ++holesFilled;
    }
    mesh.indices.insert(mesh.indices.end(),newFaces.begin(),newFaces.end());
    if (progress)
        progress("Huecos regionales cerrados: "+std::to_string(holesFilled));
}

void smoothSurface(Mesh& mesh,int iterations,const DetailRegionContext& region,
                   float detailScale,ProgressCallback progress) {
    if (iterations<=0||mesh.vertices.empty()) return;
    if (progress) progress("Suavizando la superficie sin reducir su volumen");
    std::vector<std::vector<std::uint32_t>> neighbors(mesh.vertices.size());
    auto connect=[&](std::uint32_t a,std::uint32_t b) {
        neighbors[a].push_back(b); neighbors[b].push_back(a);
    };
    for (std::size_t i=0;i+2<mesh.indices.size();i+=3) {
        const auto a=mesh.indices[i],b=mesh.indices[i+1],c=mesh.indices[i+2];
        connect(a,b); connect(b,c); connect(c,a);
    }
    for (auto& list:neighbors) {
        std::sort(list.begin(),list.end());
        list.erase(std::unique(list.begin(),list.end()),list.end());
    }
    auto pass=[&](float factor) {
        std::vector<Vec3> next(mesh.vertices.size());
        for (std::size_t i=0;i<mesh.vertices.size();++i) {
            if (neighbors[i].size()<3) { next[i]=mesh.vertices[i].position; continue; }
            Vec3 average{};
            for (const auto neighbor:neighbors[i]) average+=mesh.vertices[neighbor].position;
            average=average/static_cast<float>(neighbors[i].size());
            const float localFactor=region.contains(mesh.vertices[i].position)
                ? factor*detailScale
                : factor;
            next[i]=mesh.vertices[i].position+
                    (average-mesh.vertices[i].position)*localFactor;
        }
        for (std::size_t i=0;i<mesh.vertices.size();++i) mesh.vertices[i].position=next[i];
    };
    iterations=std::clamp(iterations,0,20);
    for (int i=0;i<iterations;++i) {
        pass(0.34f);
        pass(-0.35f);
    }
}

} // namespace

MeshPtr reconstructASC(const std::vector<std::filesystem::path>& files,
                       const ReconstructionOptions& options,
                       ReconstructionStats& stats, std::string& error,
                       ProgressCallback progress) {
    stats=ReconstructionStats{};
    error.clear();
    if (files.empty()) { error="No se encontraron archivos ASC."; return {}; }
    if (options.voxelSize<=0.0f) { error="El tamaño de voxel debe ser positivo."; return {}; }
    RegistrationMap transforms;
    if (!loadRegistrationFile(options.registrationFile,transforms,error)) return {};
    if (options.requireRegistration && transforms.empty()) {
        error="La reconstrucción requiere las matrices de registro Shining 3D.";
        return {};
    }
    std::unordered_map<IVec3,Accumulator,IVec3Hash> voxels;
    voxels.reserve(300000);
    for (const auto& file:files) {
        if (progress) progress("Leyendo "+file.filename().string());
        const int number=scanNumber(file);
        const auto transformIt=transforms.find(number);
        const bool registered=transformIt!=transforms.end();
        if (options.requireRegistration && !registered) {
            error="Falta la matriz de registro para "+file.filename().string();
            return {};
        }
        std::ifstream in(file,std::ios::binary);
        if (!in) { error="No se pudo abrir "+file.string(); return {}; }
        const std::string data((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
        const char* cursor=data.data();
        const char* end=cursor+data.size();
        Vec3 p,n{0,1,0};
        while (nextFloat(cursor,end,p.x)&&nextFloat(cursor,end,p.y)&&nextFloat(cursor,end,p.z)&&
               nextFloat(cursor,end,n.x)&&nextFloat(cursor,end,n.y)&&nextFloat(cursor,end,n.z)) {
            if (registered) {
                p=transformPoint(transformIt->second,p);
                n=normalize(transformVector(transformIt->second,n));
            }
            const IVec3 key{
                static_cast<int>(std::floor(p.x/options.voxelSize)),
                static_cast<int>(std::floor(p.y/options.voxelSize)),
                static_cast<int>(std::floor(p.z/options.voxelSize))
            };
            auto& a=voxels[key];
            a.position+=p; a.normal+=n; ++a.count;
            ++stats.inputPoints; stats.inputBounds.expand(p);
        }
        if (registered) ++stats.registeredFiles;
        ++stats.filesRead;
        if (voxels.size()>options.maximumVoxels) {
            error="Se excedió el límite de voxeles; aumente --voxel."; return {};
        }
    }
    std::unordered_set<IVec3,IVec3Hash> occupied;
    occupied.reserve(voxels.size());
    for (const auto& [key,a]:voxels)
        if (static_cast<int>(a.count)>=options.minimumSamplesPerVoxel) occupied.insert(key);
    if (occupied.empty()) { error="Ningún voxel superó el filtro de muestras."; return {}; }
    if (progress) progress("Extrayendo superficie de "+std::to_string(occupied.size())+" voxeles");
    auto mesh=surfaceFromSet(occupied,options.voxelSize);
    mesh->format="OBJ RECONSTRUIDO DESDE ASC";
    stats.occupiedVoxels=occupied.size();
    stats.outputVertices=mesh->vertices.size();
    stats.outputFaces=mesh->faceCount();
    return mesh;
}

MeshPtr reconstructRGE(const std::vector<std::filesystem::path>& files,
                       const OrderedReconstructionOptions& options,
                       ReconstructionStats& stats,std::string& error,
                       ProgressCallback progress) {
    stats=ReconstructionStats{};
    error.clear();
    if (files.empty()) { error="No se encontraron archivos RGE."; return {}; }
    if (options.pixelStride<1) { error="El stride de píxel debe ser positivo."; return {}; }
    if (options.maximumEdgeLength<=0.0f) { error="La longitud máxima de arista debe ser positiva."; return {}; }
    if (options.weldDistance<0.0f) { error="La distancia de fusión no puede ser negativa."; return {}; }
    if (options.minimumScanSupport<1) { error="El soporte mínimo debe ser al menos uno."; return {}; }
    if (options.minimumScanSupport>1&&options.weldDistance<=0.0f) {
        error="--min-support requiere una distancia positiva en --weld."; return {};
    }
    if (options.smoothingIterations<0) { error="Las iteraciones de suavizado no pueden ser negativas."; return {}; }
    if (options.detailRegionEnabled&&
        (options.detailTopFraction<0.0f||options.detailTopFraction>1.0f)) {
        error="--detail-top debe estar entre 0 y 1."; return {};
    }
    if (options.detailRegionEnabled&&options.detailMaximumEdgeLength<=0.0f) {
        error="--detail-max-edge debe ser positivo."; return {};
    }
    if (options.detailSmoothingScale<0.0f||options.detailSmoothingScale>1.0f) {
        error="--detail-smooth-scale debe estar entre 0 y 1."; return {};
    }
    if (options.detailMaximumHoleEdges<0) {
        error="--detail-fill-holes no puede ser negativo."; return {};
    }
    auto mesh=std::make_shared<Mesh>();
    mesh->format="RGE ORDERED SURFACE";
    std::vector<int> captureByVertex;
    const float triangulationMaximum=options.detailRegionEnabled
        ? std::max(options.maximumEdgeLength,options.detailMaximumEdgeLength)
        : options.maximumEdgeLength;
    const float maximumEdgeSquared=triangulationMaximum*triangulationMaximum;

    auto addTriangle=[&](std::uint32_t a,std::uint32_t b,std::uint32_t c) {
        const Vec3 pa=mesh->vertices[a].position;
        const Vec3 pb=mesh->vertices[b].position;
        const Vec3 pc=mesh->vertices[c].position;
        if (lengthSquared(pb-pa)>maximumEdgeSquared ||
            lengthSquared(pc-pa)>maximumEdgeSquared ||
            lengthSquared(pc-pb)>maximumEdgeSquared) return;
        const Vec3 geometric=cross(pb-pa,pc-pa);
        if (lengthSquared(geometric)<1e-12f) return;
        const Vec3 expected=mesh->vertices[a].normal+
                            mesh->vertices[b].normal+
                            mesh->vertices[c].normal;
        if (dot(geometric,expected)<0.0f) std::swap(b,c);
        mesh->indices.insert(mesh->indices.end(),{a,b,c});
    };

    for (const auto& file:files) {
        if (progress) progress("Triangulando "+file.filename().string());
        const int currentCapture=scanNumber(file);
        std::ifstream input(file,std::ios::binary);
        if (!input) { error="No se pudo abrir "+file.string(); return {}; }
        const std::string data((std::istreambuf_iterator<char>(input)),
                               std::istreambuf_iterator<char>());
        const std::string_view header(data.data(),std::min<std::size_t>(data.size(),2048));
        const std::size_t pointCount=headerInteger(header,"NUMBER_OF_POINTS");
        const std::size_t matrixOffset=headerInteger(header,"FIRST_TRANSFORMATION_MATRIX_BYTE");
        const std::size_t positionOffset=headerInteger(header,"FIRST_POINT_POSITION_BYTE");
        const std::size_t normalOffset=headerInteger(header,"FIRST_POINT_NORMAL_BYTE");
        const std::size_t pixelOffset=headerInteger(header,"FIRST_PIXEL_TABLE_BYTE");
        const auto missing=std::numeric_limits<std::size_t>::max();
        if (pointCount==missing || matrixOffset==missing || positionOffset==missing ||
            normalOffset==missing || pixelOffset==missing) {
            error="Cabecera RGE incompleta en "+file.filename().string();
            return {};
        }
        if (pointCount>(data.size()/8) ||
            positionOffset+pointCount*12>data.size() ||
            normalOffset+pointCount*12>data.size() ||
            pixelOffset+pointCount*8>data.size() ||
            matrixOffset+16*sizeof(double)>data.size()) {
            error="Offsets RGE inválidos en "+file.filename().string();
            return {};
        }

        Mat4 registration;
        for (int row=0;row<4;++row) for (int col=0;col<4;++col) {
            double value=0.0;
            if (!readBinary(data,matrixOffset+sizeof(double)*static_cast<std::size_t>(row*4+col),value)) {
                error="No se pudo leer la matriz de "+file.filename().string();
                return {};
            }
            registration.at(row,col)=static_cast<float>(value);
        }

        std::unordered_map<std::uint64_t,std::uint32_t> grid;
        grid.reserve(pointCount/static_cast<std::size_t>(options.pixelStride)+1);
        std::vector<std::pair<std::int32_t,std::int32_t>> pixels;
        pixels.reserve(pointCount/static_cast<std::size_t>(options.pixelStride)+1);
        for (std::size_t i=0;i<pointCount;++i) {
            std::int32_t row=0,column=0;
            if (!readBinary(data,pixelOffset+i*8,row) ||
                !readBinary(data,pixelOffset+i*8+4,column)) {
                error="Tabla de píxeles incompleta en "+file.filename().string();
                return {};
            }
            if (row<0 || column<0 ||
                row%options.pixelStride!=0 || column%options.pixelStride!=0) continue;

            float x=0.0f,y=0.0f,z=0.0f,nx=0.0f,ny=1.0f,nz=0.0f;
            readBinary(data,positionOffset+i*12,x);
            readBinary(data,positionOffset+i*12+4,y);
            readBinary(data,positionOffset+i*12+8,z);
            readBinary(data,normalOffset+i*12,nx);
            readBinary(data,normalOffset+i*12+4,ny);
            readBinary(data,normalOffset+i*12+8,nz);
            const Vec3 position=transformPoint(registration,{x,y,z});
            const Vec3 normal=normalize(transformVector(registration,{nx,ny,nz}));
            if (options.radialCropRadius>0.0f) {
                const float dx=position.x-options.radialCropCenterX;
                const float dz=position.z-options.radialCropCenterZ;
                if (dx*dx+dz*dz>
                    options.radialCropRadius*options.radialCropRadius) continue;
            }
            const auto index=static_cast<std::uint32_t>(mesh->vertices.size());
            mesh->vertices.push_back({position,normal,{}});
            captureByVertex.push_back(currentCapture);
            grid[pixelKey(row,column)]=index;
            pixels.emplace_back(row,column);
            stats.inputBounds.expand(position);
        }
        stats.inputPoints+=pointCount;
        ++stats.filesRead;
        ++stats.registeredFiles;
        if (mesh->vertices.size()>options.maximumVertices) {
            error="Se excedió el límite de vértices RGE; aumente --stride.";
            return {};
        }

        auto lookup=[&](std::int32_t row,std::int32_t column)->std::uint32_t {
            const auto it=grid.find(pixelKey(row,column));
            return it==grid.end()?std::numeric_limits<std::uint32_t>::max():it->second;
        };
        const auto invalid=std::numeric_limits<std::uint32_t>::max();
        const int step=options.pixelStride;
        for (const auto& [row,column]:pixels) {
            const std::uint32_t a=lookup(row,column);
            const std::uint32_t b=lookup(row,column+step);
            const std::uint32_t c=lookup(row+step,column);
            const std::uint32_t d=lookup(row+step,column+step);
            const int available=static_cast<int>(a!=invalid)+static_cast<int>(b!=invalid)+
                                static_cast<int>(c!=invalid)+static_cast<int>(d!=invalid);
            if (available<3) continue;
            if (available==3) {
                if (a==invalid) addTriangle(b,d,c);
                else if (b==invalid) addTriangle(a,d,c);
                else if (c==invalid) addTriangle(a,b,d);
                else addTriangle(a,c,b);
                continue;
            }
            const float diagonalAD=lengthSquared(mesh->vertices[d].position-mesh->vertices[a].position);
            const float diagonalBC=lengthSquared(mesh->vertices[c].position-mesh->vertices[b].position);
            if (diagonalAD<diagonalBC) {
                addTriangle(a,d,c);
                addTriangle(a,b,d);
            } else {
                addTriangle(a,c,b);
                addTriangle(b,c,d);
            }
        }
    }
    if (mesh->indices.empty()) {
        error="La triangulación RGE no produjo caras; revise --stride y --max-edge.";
        return {};
    }

    compactReferencedVertices(*mesh,&captureByVertex);
    mesh->updateBounds();
    const DetailRegionContext detailRegion=makeDetailRegion(*mesh,options);
    filterRegionalEdges(*mesh,captureByVertex,options,detailRegion,progress);
    if (!fuseOrderedSurface(*mesh,captureByVertex,options,error,progress)) return {};
    if (!filterConnectedComponents(*mesh,options,detailRegion,error,progress)) return {};
    fillDetailHoles(*mesh,detailRegion,options.detailMaximumHoleEdges,progress);
    smoothSurface(*mesh,options.smoothingIterations,detailRegion,
                  options.detailSmoothingScale,progress);
    mesh->updateBounds();
    if (options.centerOutput && mesh->bounds.valid()) {
        const Vec3 center=mesh->bounds.center();
        for (auto& vertex:mesh->vertices) vertex.position-=center;
    }
    if (options.rotateXDegrees!=0.0f) {
        const Mat4 rotation=Mat4::rotationX(options.rotateXDegrees);
        for (auto& vertex:mesh->vertices) {
            vertex.position=transformPoint(rotation,vertex.position);
            vertex.normal=normalize(transformVector(rotation,vertex.normal));
        }
    }
    mesh->updateBounds();
    mesh->recomputeNormals();
    mesh->generatePlanarUVs();
    if (options.weldDistance>0.0f||options.keepLargestComponent||
        options.minimumComponentFaces>0||options.smoothingIterations>0)
        mesh->format=options.detailRegionEnabled
            ?"RGE REGIONAL DETAIL SURFACE"
            :"RGE CLEAN FUSED SURFACE";
    stats.outputVertices=mesh->vertices.size();
    stats.outputFaces=mesh->faceCount();
    return mesh;
}

MeshPtr booleanVoxelCSG(const SceneObject& a, const SceneObject& b,
                       BooleanOperation operation, int resolution,
                       std::string& error) {
    error.clear();
    if (!a.mesh || !b.mesh || a.mesh->primitive!=PrimitiveType::Triangles ||
        b.mesh->primitive!=PrimitiveType::Triangles) {
        error="Las operaciones booleanas requieren dos mallas trianguladas."; return {};
    }
    AABB box=a.worldBounds(); box.expand(b.worldBounds());
    if (!box.valid()) { error="Límites geométricos inválidos."; return {}; }
    resolution=std::clamp(resolution,16,96);
    const Vec3 size=box.size();
    const float largest=std::max({size.x,size.y,size.z,1e-5f});
    const float cell=largest/static_cast<float>(resolution);
    const Vec3 origin=box.lower-Vec3{cell*2,cell*2,cell*2};
    const int nx=std::max(5,static_cast<int>(std::ceil(size.x/cell))+5);
    const int ny=std::max(5,static_cast<int>(std::ceil(size.y/cell))+5);
    const int nz=std::max(5,static_cast<int>(std::ceil(size.z/cell))+5);
    const BoolGrid ga=voxelizeSolid(a,origin,nx,ny,nz,cell);
    const BoolGrid gb=voxelizeSolid(b,origin,nx,ny,nz,cell);
    std::unordered_set<IVec3,IVec3Hash> result;
    for (int z=0;z<nz;++z) for (int y=0;y<ny;++y) for (int x=0;x<nx;++x) {
        const auto i=flat(x,y,z,nx,ny);
        bool keep=false;
        switch (operation) {
            case BooleanOperation::Union: keep=ga.solid[i]||gb.solid[i]; break;
            case BooleanOperation::Intersection: keep=ga.solid[i]&&gb.solid[i]; break;
            case BooleanOperation::Difference: keep=ga.solid[i]&&!gb.solid[i]; break;
        }
        if (keep) result.insert({x,y,z});
    }
    if (result.empty()) { error="La operación produjo una malla vacía."; return {}; }
    auto mesh=surfaceFromSet(result,cell,origin);
    mesh->format="CSG_VOXEL";
    return mesh;
}

} // namespace scan3d
