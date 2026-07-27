#pragma once

#include "scan3d/Math.hpp"

namespace scan3d {

class Camera {
public:
    Vec3 position{0.0f,1.5f,8.0f};
    float yaw=-90.0f;
    float pitch=-8.0f;
    float fieldOfView=55.0f;

    Vec3 forward() const;
    Vec3 right() const;
    Vec3 up() const;
    void moveForward(float amount);
    void moveRight(float amount);
    void moveUp(float amount);
    void rotate(float deltaYaw,float deltaPitch);
    Vec3 rayDirection(float pixelX,float pixelY,float width,float height) const;
};

} // namespace scan3d

