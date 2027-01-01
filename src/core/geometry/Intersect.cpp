#include "geometry/Intersect.h"

#include <algorithm>
#include <cmath>

namespace wakesim {
namespace {

int sgn(float v) { return (v > 0.0f) - (v < 0.0f); }
float orient(Vec2 a, Vec2 b, Vec2 c) { return cross(b - a, c - a); }

// collinear c within ab bounds
bool onSegment(Vec2 a, Vec2 b, Vec2 c) {
    return std::min(a.x, b.x) <= c.x && c.x <= std::max(a.x, b.x) && std::min(a.y, b.y) <= c.y &&
           c.y <= std::max(a.y, b.y);
}

// only contacts at shared vertices are allowed
bool noForbiddenContact(std::span<const Polyline> placed, std::span<const Vec2> cand, bool closing) {
    const size_t candPieces = cand.size() - 1;
    for (size_t s = 0; s < placed.size(); ++s) {
        const Polyline& seg = placed[s];
        const size_t segPieces = seg.size() - 1;
        for (size_t k = 0; k < segPieces; ++k) {
            for (size_t j = 0; j < candPieces; ++j) {
                SegHit h = segmentIntersect(cand[j], cand[j + 1], seg[k], seg[k + 1]);
                if (h == SegHit::None) continue;
                if (h == SegHit::Point) {
                    // shared endpoint, so they meet only there
                    bool atLast = s + 1 == placed.size() && k + 1 == segPieces && j == 0 && cand[0] == seg[k + 1];
                    bool atFirst = closing && s == 0 && k == 0 && j + 1 == candPieces && cand[j + 1] == seg[0];
                    if (atLast || atFirst) continue;
                }
                return false;
            }
        }
    }
    return true;
}

}

SegHit segmentIntersect(Vec2 a, Vec2 b, Vec2 c, Vec2 d) {
    float o1 = orient(a, b, c), o2 = orient(a, b, d), o3 = orient(c, d, a), o4 = orient(c, d, b);
    if (o1 == 0.0f && o2 == 0.0f && o3 == 0.0f && o4 == 0.0f) {
        // collinear: compare along dominant axis
        Vec2 dir = (b == a) ? d - c : b - a;
        bool useX = std::fabs(dir.x) >= std::fabs(dir.y);
        auto key = [&](Vec2 p) { return useX ? p.x : p.y; };
        float lo1 = std::min(key(a), key(b)), hi1 = std::max(key(a), key(b));
        float lo2 = std::min(key(c), key(d)), hi2 = std::max(key(c), key(d));
        float ov = std::min(hi1, hi2) - std::max(lo1, lo2);
        if (ov > 0.0f) return SegHit::Overlap;
        if (ov == 0.0f) return SegHit::Point;
        return SegHit::None;
    }
    if (sgn(o1) * sgn(o2) < 0 && sgn(o3) * sgn(o4) < 0) return SegHit::Point;
    if ((o1 == 0.0f && onSegment(a, b, c)) || (o2 == 0.0f && onSegment(a, b, d)) ||
        (o3 == 0.0f && onSegment(c, d, a)) || (o4 == 0.0f && onSegment(c, d, b)))
        return SegHit::Point;
    return SegHit::None;
}

bool candidateValid(std::span<const Polyline> placed, std::span<const Vec2> candidate, float minLength) {
    if (candidate.size() < 2) return false;
    if (length(candidate.back() - candidate.front()) < minLength) return false;
    return noForbiddenContact(placed, candidate, false);
}

Outline closedPolygon(std::span<const Polyline> placed, std::span<const Vec2> closing) {
    Outline poly;
    for (const Polyline& seg : placed) poly.insert(poly.end(), seg.begin(), seg.end() - 1);
    if (closing.size() >= 2) poly.insert(poly.end(), closing.begin(), closing.end() - 1);
    makeCounterClockwise(poly);
    return poly;
}

bool closingValid(std::span<const Polyline> placed, std::span<const Vec2> closing, float minLength) {
    if (placed.size() < 2 || closing.size() < 2) return false;  // min 3 vertices
    if (length(closing.back() - closing.front()) < minLength) return false;
    if (!noForbiddenContact(placed, closing, true)) return false;
    Outline poly = closedPolygon(placed, closing);
    return std::fabs(signedArea(poly)) >= kMinShapeArea;
}

}
