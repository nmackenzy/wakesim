#include "geometry/Shapes.h"

#include <cmath>
#include <numbers>

namespace wakesim {

Outline circleOutline() {
    Outline o;
    o.reserve(kCircleSides);
    const float r = 0.5f * kCircleDiameter;
    for (int i = 0; i < kCircleSides; ++i) {
        float a = 2.0f * std::numbers::pi_v<float> * float(i) / float(kCircleSides);
        o.push_back({r * std::cos(a), r * std::sin(a)});
    }
    return o;
}

Outline squareOutline() {
    const float h = 0.5f * kSquareSide;
    return {{-h, -h}, {h, -h}, {h, h}, {-h, h}};
}

float nacaHalfThickness(float x, float t) {
    return 5.0f * t *
           (0.2969f * std::sqrt(x) - 0.1260f * x - 0.3516f * x * x + 0.2843f * x * x * x - 0.1036f * x * x * x * x);
}

Outline naca0012Raw(float chord) {
    // cosine spacing, upper te to le, then lower le to te
    const int n = kAirfoilPointsPerSide;
    auto station = [&](int k) { return 0.5f * (1.0f - std::cos(std::numbers::pi_v<float> * float(k) / float(n))); };
    Outline o;
    o.reserve(size_t(2 * n));
    for (int k = n; k >= 1; --k) {
        float x = station(k);
        o.push_back({x * chord, nacaHalfThickness(x, kNacaThickness) * chord});
    }
    for (int k = 0; k < n; ++k) {
        float x = station(k);
        o.push_back({x * chord, -nacaHalfThickness(x, kNacaThickness) * chord});
    }
    return o;
}

Outline airfoilOutline() {
    Outline o = naca0012Raw(kAirfoilChord);
    makeCounterClockwise(o);
    recentre(o);  // pivot at centroid
    return o;
}

void flattenConnector(Vec2 p0, Vec2 p1, Connector c, std::vector<Vec2>& out) {
    out.clear();
    if (c == Connector::Line) {
        out.push_back(p0);
        out.push_back(p1);
        return;
    }
    // quadratic bezier
    Vec2 d = p1 - p0;
    float len = length(d);
    Vec2 n = len > 0.0f ? perpLeft(d / len) : Vec2{};
    float s = c == Connector::ArcLeft ? 1.0f : -1.0f;
    Vec2 ctrl = (p0 + p1) * 0.5f + n * (s * 0.3f * len);
    out.reserve(kArcPieces + 1);
    out.push_back(p0);
    for (int i = 1; i < kArcPieces; ++i) {
        float t = float(i) / float(kArcPieces), u = 1.0f - t;
        out.push_back(p0 * (u * u) + ctrl * (2.0f * u * t) + p1 * (t * t));
    }
    out.push_back(p1);
}

std::vector<Vec2> flattenConnector(Vec2 p0, Vec2 p1, Connector c) {
    std::vector<Vec2> v;
    flattenConnector(p0, p1, c, v);
    return v;
}

}
