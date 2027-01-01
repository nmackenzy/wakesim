#pragma once
#include <span>
#include <vector>

#include "geometry/Outline.h"
#include "math/Vec2.h"

namespace wakesim {

enum class SegHit {
    None,
    Point,    // single contact
    Overlap,  // collinear, positive length
};

SegHit segmentIntersect(Vec2 a, Vec2 b, Vec2 c, Vec2 d);

// flattened, first point = start vertex
using Polyline = std::vector<Vec2>;

// candidate starts at the last vertex
bool candidateValid(std::span<const Polyline> placed, std::span<const Vec2> candidate, float minLength);

inline constexpr float kMinShapeArea = 1e-6f;

// closes to the first vertex, checks area
bool closingValid(std::span<const Polyline> placed, std::span<const Vec2> closing, float minLength);

// one ccw polygon, joints once
Outline closedPolygon(std::span<const Polyline> placed, std::span<const Vec2> closing);

}
