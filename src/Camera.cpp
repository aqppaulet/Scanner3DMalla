#include "scan3d/Camera.hpp"

#include <algorithm>

namespace scan3d {

Vec3 Camera::forward() const {
    const float cy=std::cos(radians(yaw)),sy=std::sin(radians(yaw));
    const float cp=std::cos(radians(pitch)),sp=std::sin(radians(pitch));
    return normalize({cy*cp,sp,sy*cp});
}
Vec3 Camera::right() const { return normalize(cross(forward(),{0,1,0})); }
Vec3 Camera::up() const { return normalize(cross(right(),forward())); }
void Camera::moveForward(float amount) { position+=forward()*amount; }
void Camera::moveRight(float amount) { position+=right()*amount; }
void Camera::moveUp(float amount) { position.y+=amount; }
void Camera::rotate(float deltaYaw,float deltaPitch) {
    yaw+=deltaYaw; pitch=std::clamp(pitch+deltaPitch,-89.0f,89.0f);
}
Vec3 Camera::rayDirection(float pixelX,float pixelY,float width,float height) const {
    const float aspect=width/std::max(height,1.0f);
    const float tanHalf=std::tan(radians(fieldOfView)*0.5f);
    const float nx=(2.0f*pixelX/width-1.0f)*aspect*tanHalf;
    const float ny=(1.0f-2.0f*pixelY/height)*tanHalf;
    return normalize(forward()+right()*nx+up()*ny);
}

} // namespace scan3d

