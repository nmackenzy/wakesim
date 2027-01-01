#include "geometry/HitTest.h"

namespace wakesim {

// winding number, after dan sunday
int windingNumber(std::span<const Vec2> poly, Vec2 p) {
    int wn = 0;
    const size_t n = poly.size();
    for (size_t i = 0; i < n; ++i) {
        Vec2 a = poly[i], b = poly[(i + 1) % n];
        float side = cross(b - a, p - a);
        if (a.y <= p.y) {
            if (b.y > p.y && side > 0.0f) ++wn;  // upward, p left
        } else {
            if (b.y <= p.y && side < 0.0f) --wn;  // downward, p right
        }
    }
    return wn;
}

bool hitBody(std::span<const Vec2> localOutline, const Transform2& t, Vec2 world) {
    return windingNumber(localOutline, t.inverse(world)) != 0;
}

}
