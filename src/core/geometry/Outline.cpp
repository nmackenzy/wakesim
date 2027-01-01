#include "geometry/Outline.h"

#include <algorithm>
#include <limits>

namespace wakesim {

float signedArea(std::span<const Vec2> poly) {
    float a = 0.0f;
    const size_t n = poly.size();
    for (size_t i = 0; i < n; ++i) a += cross(poly[i], poly[(i + 1) % n]);
    return 0.5f * a;
}

Vec2 centroid(std::span<const Vec2> poly) {
    // relative to first vertex, limits cancellation
    const size_t n = poly.size();
    if (n == 0) return {};
    const Vec2 o = poly[0];
    float a2 = 0.0f;
    Vec2 c{};
    for (size_t i = 0; i < n; ++i) {
        Vec2 p = poly[i] - o, q = poly[(i + 1) % n] - o;
        float k = cross(p, q);
        a2 += k;
        c += (p + q) * k;
    }
    if (a2 == 0.0f) return o;
    return o + c / (3.0f * a2);
}

void makeCounterClockwise(Outline& poly) {
    if (signedArea(poly) < 0.0f) std::reverse(poly.begin(), poly.end());
}

Vec2 recentre(Outline& poly) {
    Vec2 c = centroid(poly);
    for (Vec2& p : poly) p -= c;
    return c;
}

Bounds bounds(std::span<const Vec2> poly) {
    constexpr float inf = std::numeric_limits<float>::infinity();
    Bounds b{{inf, inf}, {-inf, -inf}};
    for (Vec2 p : poly) {
        b.min.x = std::min(b.min.x, p.x);
        b.min.y = std::min(b.min.y, p.y);
        b.max.x = std::max(b.max.x, p.x);
        b.max.y = std::max(b.max.y, p.y);
    }
    return b;
}

void transformInto(std::span<const Vec2> local, const Transform2& t, std::vector<Vec2>& out) {
    out.resize(local.size());
    for (size_t i = 0; i < local.size(); ++i) out[i] = t.apply(local[i]);
}

float projectedHeight(std::span<const Vec2> local, const Transform2& t) {
    float lo = std::numeric_limits<float>::infinity(), hi = -lo;
    for (Vec2 p : local) {
        float y = t.apply(p).y;
        lo = std::min(lo, y);
        hi = std::max(hi, y);
    }
    return local.empty() ? 0.0f : hi - lo;
}

}
