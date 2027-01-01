#pragma once
// world = center + rotate(angle) * scale * local
#include <cmath>

#include "math/Vec2.h"

namespace wakesim {

struct Transform2 {
    Vec2 center{};
    float scale = 1.0f;
    float angle = 0.0f;  // radians, ccw

    Vec2 apply(Vec2 local) const {
        float c = std::cos(angle), s = std::sin(angle);
        Vec2 p = local * scale;
        return {center.x + c * p.x - s * p.y, center.y + s * p.x + c * p.y};
    }
    Vec2 inverse(Vec2 world) const {
        float c = std::cos(angle), s = std::sin(angle);
        Vec2 d = world - center;
        return Vec2{c * d.x + s * d.y, -s * d.x + c * d.y} / scale;
    }
};

}
