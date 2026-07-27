#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace scan3d {

constexpr float kPi = 3.14159265358979323846f;
constexpr float radians(float degrees) { return degrees * kPi / 180.0f; }

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    float& operator[](int i) { return (&x)[i]; }
    const float& operator[](int i) const { return (&x)[i]; }
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator-(Vec3 a) { return {-a.x, -a.y, -a.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec3 operator*(float s, Vec3 a) { return a * s; }
inline Vec3 operator/(Vec3 a, float s) { return {a.x / s, a.y / s, a.z / s}; }
inline Vec3& operator+=(Vec3& a, Vec3 b) { a = a + b; return a; }
inline Vec3& operator-=(Vec3& a, Vec3 b) { a = a - b; return a; }

inline float dot(Vec3 a, Vec3 b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x};
}
inline float lengthSquared(Vec3 v) { return dot(v, v); }
inline float length(Vec3 v) { return std::sqrt(lengthSquared(v)); }
inline Vec3 normalize(Vec3 v) {
    const float len = length(v);
    return len > 1e-8f ? v / len : Vec3{0.0f, 1.0f, 0.0f};
}
inline Vec3 min(Vec3 a, Vec3 b) {
    return {std::min(a.x,b.x), std::min(a.y,b.y), std::min(a.z,b.z)};
}
inline Vec3 max(Vec3 a, Vec3 b) {
    return {std::max(a.x,b.x), std::max(a.y,b.y), std::max(a.z,b.z)};
}

struct Mat4 {
    std::array<float, 16> m{};

    float& at(int row, int col) { return m[static_cast<std::size_t>(col*4 + row)]; }
    const float& at(int row, int col) const { return m[static_cast<std::size_t>(col*4 + row)]; }
    const float* data() const { return m.data(); }

    static Mat4 identity() {
        Mat4 r;
        r.at(0,0)=r.at(1,1)=r.at(2,2)=r.at(3,3)=1.0f;
        return r;
    }
    static Mat4 translation(Vec3 v) {
        Mat4 r = identity();
        r.at(0,3)=v.x; r.at(1,3)=v.y; r.at(2,3)=v.z;
        return r;
    }
    static Mat4 scaling(Vec3 v) {
        Mat4 r = identity();
        r.at(0,0)=v.x; r.at(1,1)=v.y; r.at(2,2)=v.z;
        return r;
    }
    static Mat4 rotationX(float degrees) {
        Mat4 r = identity(); const float c=std::cos(radians(degrees)), s=std::sin(radians(degrees));
        r.at(1,1)=c; r.at(1,2)=-s; r.at(2,1)=s; r.at(2,2)=c; return r;
    }
    static Mat4 rotationY(float degrees) {
        Mat4 r = identity(); const float c=std::cos(radians(degrees)), s=std::sin(radians(degrees));
        r.at(0,0)=c; r.at(0,2)=s; r.at(2,0)=-s; r.at(2,2)=c; return r;
    }
    static Mat4 rotationZ(float degrees) {
        Mat4 r = identity(); const float c=std::cos(radians(degrees)), s=std::sin(radians(degrees));
        r.at(0,0)=c; r.at(0,1)=-s; r.at(1,0)=s; r.at(1,1)=c; return r;
    }
};

inline Mat4 operator*(const Mat4& a, const Mat4& b) {
    Mat4 r;
    for (int col=0; col<4; ++col)
        for (int row=0; row<4; ++row)
            for (int k=0; k<4; ++k)
                r.at(row,col) += a.at(row,k)*b.at(k,col);
    return r;
}

inline Vec3 transformPoint(const Mat4& m, Vec3 v) {
    const float x=m.at(0,0)*v.x+m.at(0,1)*v.y+m.at(0,2)*v.z+m.at(0,3);
    const float y=m.at(1,0)*v.x+m.at(1,1)*v.y+m.at(1,2)*v.z+m.at(1,3);
    const float z=m.at(2,0)*v.x+m.at(2,1)*v.y+m.at(2,2)*v.z+m.at(2,3);
    const float w=m.at(3,0)*v.x+m.at(3,1)*v.y+m.at(3,2)*v.z+m.at(3,3);
    return std::abs(w)>1e-8f ? Vec3{x/w,y/w,z/w} : Vec3{x,y,z};
}

inline Vec3 transformVector(const Mat4& m, Vec3 v) {
    return {
        m.at(0,0)*v.x+m.at(0,1)*v.y+m.at(0,2)*v.z,
        m.at(1,0)*v.x+m.at(1,1)*v.y+m.at(1,2)*v.z,
        m.at(2,0)*v.x+m.at(2,1)*v.y+m.at(2,2)*v.z
    };
}

struct Transform {
    Vec3 position{};
    Vec3 rotation{};
    Vec3 scale{1.0f,1.0f,1.0f};

    Mat4 matrix() const {
        return Mat4::translation(position) *
               Mat4::rotationZ(rotation.z) *
               Mat4::rotationY(rotation.y) *
               Mat4::rotationX(rotation.x) *
               Mat4::scaling(scale);
    }
};

struct AABB {
    Vec3 lower{ std::numeric_limits<float>::infinity(),
                std::numeric_limits<float>::infinity(),
                std::numeric_limits<float>::infinity() };
    Vec3 upper{ -std::numeric_limits<float>::infinity(),
                -std::numeric_limits<float>::infinity(),
                -std::numeric_limits<float>::infinity() };

    bool valid() const { return lower.x<=upper.x && lower.y<=upper.y && lower.z<=upper.z; }
    void expand(Vec3 p) { lower=scan3d::min(lower,p); upper=scan3d::max(upper,p); }
    void expand(const AABB& b) { if (b.valid()) { expand(b.lower); expand(b.upper); } }
    Vec3 center() const { return (lower+upper)*0.5f; }
    Vec3 size() const { return upper-lower; }
    float diagonal() const { return length(size()); }
};

inline AABB transformed(const AABB& box, const Mat4& m) {
    AABB out;
    for (int i=0;i<8;++i) {
        Vec3 p{
            (i&1)?box.upper.x:box.lower.x,
            (i&2)?box.upper.y:box.lower.y,
            (i&4)?box.upper.z:box.lower.z
        };
        out.expand(transformPoint(m,p));
    }
    return out;
}

inline bool intersectRayAABB(Vec3 origin, Vec3 direction, const AABB& box, float& tHit) {
    float tMin=0.0f, tMax=std::numeric_limits<float>::infinity();
    for (int axis=0;axis<3;++axis) {
        if (std::abs(direction[axis])<1e-8f) {
            if (origin[axis]<box.lower[axis] || origin[axis]>box.upper[axis]) return false;
            continue;
        }
        float a=(box.lower[axis]-origin[axis])/direction[axis];
        float b=(box.upper[axis]-origin[axis])/direction[axis];
        if (a>b) std::swap(a,b);
        tMin=std::max(tMin,a); tMax=std::min(tMax,b);
        if (tMin>tMax) return false;
    }
    tHit=tMin;
    return true;
}

} // namespace scan3d

