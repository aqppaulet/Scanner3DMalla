#include "scan3d/Mesh.hpp"

#include <algorithm>

namespace scan3d {

void Mesh::updateBounds() {
    bounds=AABB{};
    for (const auto& v:vertices) bounds.expand(v.position);
}

void Mesh::recomputeNormals() {
    if (primitive!=PrimitiveType::Triangles) return;
    for (auto& v:vertices) v.normal={0,0,0};
    for (std::size_t i=0;i+2<indices.size();i+=3) {
        Vertex& a=vertices[indices[i]];
        Vertex& b=vertices[indices[i+1]];
        Vertex& c=vertices[indices[i+2]];
        const Vec3 n=cross(b.position-a.position,c.position-a.position);
        a.normal+=n; b.normal+=n; c.normal+=n;
    }
    for (auto& v:vertices) v.normal=normalize(v.normal);
}

void Mesh::generatePlanarUVs() {
    updateBounds();
    const Vec3 s=bounds.size();
    const float dx=std::max(s.x,1e-6f), dz=std::max(s.z,1e-6f);
    for (auto& v:vertices)
        v.uv={(v.position.x-bounds.lower.x)/dx,(v.position.z-bounds.lower.z)/dz};
}

MeshPtr makeCube(float size) {
    auto m=std::make_shared<Mesh>();
    const float h=size*0.5f;
    const Vec3 p[]={{-h,-h,-h},{h,-h,-h},{h,h,-h},{-h,h,-h},
                    {-h,-h,h},{h,-h,h},{h,h,h},{-h,h,h}};
    for (Vec3 v:p) m->vertices.push_back({v});
    const std::uint32_t f[]={
        0,2,1,0,3,2, 4,5,6,4,6,7,
        0,1,5,0,5,4, 3,7,6,3,6,2,
        0,4,7,0,7,3, 1,2,6,1,6,5
    };
    m->indices.assign(std::begin(f),std::end(f));
    m->format="PRIMITIVE_CUBE"; m->updateBounds(); m->recomputeNormals(); m->generatePlanarUVs();
    return m;
}

MeshPtr makeSphere(float radius, int slices, int stacks) {
    auto m=std::make_shared<Mesh>();
    slices=std::max(3,slices); stacks=std::max(2,stacks);
    for (int y=0;y<=stacks;++y) {
        const float v=static_cast<float>(y)/stacks;
        const float phi=v*kPi;
        for (int x=0;x<=slices;++x) {
            const float u=static_cast<float>(x)/slices;
            const float theta=u*2.0f*kPi;
            Vec3 n{std::sin(phi)*std::cos(theta),std::cos(phi),std::sin(phi)*std::sin(theta)};
            m->vertices.push_back({n*radius,n,{u,1.0f-v}});
        }
    }
    for (int y=0;y<stacks;++y) for (int x=0;x<slices;++x) {
        const auto a=static_cast<std::uint32_t>(y*(slices+1)+x);
        const auto b=a+static_cast<std::uint32_t>(slices+1);
        m->indices.insert(m->indices.end(),{a,b,a+1,a+1,b,b+1});
    }
    m->format="PRIMITIVE_SPHERE"; m->updateBounds();
    return m;
}

MeshPtr makeCylinder(float radius, float height, int slices) {
    auto m=std::make_shared<Mesh>();
    slices=std::max(3,slices);
    const float h=height*0.5f;
    for (int y=0;y<2;++y) for (int i=0;i<slices;++i) {
        const float u=static_cast<float>(i)/slices, a=u*2.0f*kPi;
        Vec3 n{std::cos(a),0,std::sin(a)};
        m->vertices.push_back({{n.x*radius,y?h:-h,n.z*radius},n,{u,static_cast<float>(y)}});
    }
    for (int i=0;i<slices;++i) {
        const std::uint32_t j=static_cast<std::uint32_t>((i+1)%slices);
        const std::uint32_t a=static_cast<std::uint32_t>(i), b=j;
        const std::uint32_t c=static_cast<std::uint32_t>(slices+i), d=static_cast<std::uint32_t>(slices)+j;
        m->indices.insert(m->indices.end(),{a,c,b,b,c,d});
    }
    const std::uint32_t bottom=static_cast<std::uint32_t>(m->vertices.size());
    m->vertices.push_back({{0,-h,0},{0,-1,0},{0.5f,0.5f}});
    const std::uint32_t top=static_cast<std::uint32_t>(m->vertices.size());
    m->vertices.push_back({{0,h,0},{0,1,0},{0.5f,0.5f}});
    for (int i=0;i<slices;++i) {
        const auto j=static_cast<std::uint32_t>((i+1)%slices);
        m->indices.insert(m->indices.end(),{bottom,j,static_cast<std::uint32_t>(i),
                                           top,static_cast<std::uint32_t>(slices+i),
                                           static_cast<std::uint32_t>(slices)+j});
    }
    m->format="PRIMITIVE_CYLINDER"; m->updateBounds(); m->recomputeNormals();
    return m;
}

} // namespace scan3d

