#pragma once
#include <span>
#include <vector>

#include "math/Transform2.h"
#include "math/Vec2.h"

namespace wakesim {

using Outline = std::vector<Vec2>;  // implicitly closed

// positive = ccw
float signedArea(std::span<const Vec2> poly);
Vec2 centroid(std::span<const Vec2> poly);
// reverse if clockwise
void makeCounterClockwise(Outline& poly);
// centroid to origin, returns old centroid
Vec2 recentre(Outline& poly);

struct Bounds {
    Vec2 min{}, max{};
};
Bounds bounds(std::span<const Vec2> poly);

void transformInto(std::span<const Vec2> local, const Transform2& t, std::vector<Vec2>& out);

// height after transform
float projectedHeight(std::span<const Vec2> local, const Transform2& t);

}
