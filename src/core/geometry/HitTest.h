#pragma once
#include <span>

#include "math/Transform2.h"
#include "math/Vec2.h"

namespace wakesim {

// non-zero = inside
int windingNumber(std::span<const Vec2> poly, Vec2 p);

bool hitBody(std::span<const Vec2> localOutline, const Transform2& t, Vec2 world);

}
