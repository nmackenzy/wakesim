#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <numbers>
#include <vector>

#include "geometry/HitTest.h"
#include "geometry/Intersect.h"
#include "geometry/Outline.h"
#include "geometry/Rasterize.h"
#include "geometry/Shapes.h"
#include "model/Units.h"

using namespace wakesim;
using Catch::Matchers::WithinAbs;

namespace {

constexpr double kTol = 1e-5;

Polyline line(Vec2 a, Vec2 b) { return {a, b}; }

}

TEST_CASE("segment intersection primitives", "[geometry]") {
    SECTION("crossing") { CHECK(segmentIntersect({0, 0}, {1, 1}, {0, 1}, {1, 0}) == SegHit::Point); }
    SECTION("disjoint") { CHECK(segmentIntersect({0, 0}, {1, 0}, {0, 1}, {1, 1}) == SegHit::None); }
    SECTION("touching: endpoint on interior") { CHECK(segmentIntersect({0, 0}, {2, 0}, {1, 0}, {1, 1}) == SegHit::Point); }
    SECTION("touching: shared endpoint") { CHECK(segmentIntersect({0, 0}, {1, 0}, {1, 0}, {1, 1}) == SegHit::Point); }
    SECTION("collinear overlap") { CHECK(segmentIntersect({0, 0}, {2, 0}, {1, 0}, {3, 0}) == SegHit::Overlap); }
    SECTION("collinear end to end") { CHECK(segmentIntersect({0, 0}, {1, 0}, {1, 0}, {2, 0}) == SegHit::Point); }
    SECTION("collinear apart") { CHECK(segmentIntersect({0, 0}, {1, 0}, {2, 0}, {3, 0}) == SegHit::None); }
    SECTION("near miss") { CHECK(segmentIntersect({0, 0}, {1, 0}, {0.5f, 0.001f}, {0.5f, 1}) == SegHit::None); }
}

TEST_CASE("candidate rules", "[geometry]") {
    const float minLen = 0.01f;
    // placed: (0,0) (1,0) (1,1)
    std::vector<Polyline> placed{line({0, 0}, {1, 0}), line({1, 0}, {1, 1})};

    SECTION("meeting the previous segment at the shared vertex is allowed") {
        CHECK(candidateValid(placed, line({1, 1}, {0.5f, 1.5f}), minLen));
    }
    SECTION("crossing an earlier segment is rejected") {
        CHECK_FALSE(candidateValid(placed, line({1, 1}, {0.5f, -0.5f}), minLen));
    }
    SECTION("touching an earlier segment is rejected") {
        CHECK_FALSE(candidateValid(placed, line({1, 1}, {0.5f, 0}), minLen));
    }
    SECTION("touching an earlier vertex is rejected") {
        CHECK_FALSE(candidateValid(placed, line({1, 1}, {0, 0}), minLen));
    }
    SECTION("doubling back along the previous segment is rejected (collinear overlap)") {
        CHECK_FALSE(candidateValid(placed, line({1, 1}, {1, 0.5f}), minLen));
    }
    SECTION("continuing straight from the previous segment is allowed") {
        CHECK(candidateValid(placed, line({1, 1}, {1, 2}), minLen));
    }
    SECTION("an arc that bulges across the previous segment is rejected") {
        // arc bulges into the placed segment
        std::vector<Polyline> one{line({0, 0}, {1, 0})};
        CHECK(candidateValid(one, line({1, 0}, {0, 0.1f}), minLen));
        CHECK_FALSE(candidateValid(one, flattenConnector({1, 0}, {0, 0.1f}, Connector::ArcLeft), minLen));
        CHECK(candidateValid(one, flattenConnector({1, 0}, {0, 0.1f}, Connector::ArcRight), minLen));
    }
    SECTION("an arc meeting the previous segment only at the shared vertex is allowed") {
        CHECK(candidateValid(placed, flattenConnector({1, 1}, {0.2f, 1.2f}, Connector::ArcLeft), minLen));
    }
    SECTION("shorter than the minimum length is rejected") {
        CHECK_FALSE(candidateValid(placed, line({1, 1}, {1.005f, 1.005f}), minLen));
    }
    SECTION("first segment only checks length") {
        std::vector<Polyline> none;
        CHECK(candidateValid(none, line({0, 0}, {1, 0}), minLen));
        CHECK_FALSE(candidateValid(none, line({0, 0}, {0.001f, 0}), minLen));
    }
}

TEST_CASE("closing rules", "[geometry]") {
    const float minLen = 0.01f;
    SECTION("closing a triangle meets the first segment at the first vertex") {
        std::vector<Polyline> placed{line({0, 0}, {1, 0}), line({1, 0}, {0.5f, 1})};
        CHECK(closingValid(placed, line({0.5f, 1}, {0, 0}), minLen));
    }
    SECTION("a closing segment crossing an earlier segment is rejected") {
        // closing crosses the middle
        std::vector<Polyline> placed{line({0, 0}, {1, 0}), line({1, 0}, {0, 1}), line({0, 1}, {1, 1})};
        CHECK_FALSE(closingValid(placed, line({1, 1}, {0, 0}), minLen));
    }
    SECTION("a closing segment overlapping the first segment is rejected") {
        // closing overlaps the first segment
        std::vector<Polyline> placed{line({0, 0}, {2, 0}), line({2, 0}, {1, 1}), line({1, 1}, {1, 0})};
        CHECK_FALSE(closingValid(placed, line({1, 0}, {0, 0}), minLen));
    }
    SECTION("a degenerate area is rejected") {
        std::vector<Polyline> placed{line({0, 0}, {0.1f, 0}), line({0.1f, 0}, {0.1f, 0.000005f})};
        CHECK_FALSE(closingValid(placed, line({0.1f, 0.000005f}, {0, 0}), 0.0f));
    }
    SECTION("fewer than three vertices cannot close") {
        std::vector<Polyline> placed{line({0, 0}, {1, 0})};
        CHECK_FALSE(closingValid(placed, line({1, 0}, {0, 0}), minLen));
    }
}

TEST_CASE("circle area and centroid", "[geometry]") {
    Outline c = circleOutline();
    REQUIRE(c.size() == 128);
    double r = 0.0625;
    CHECK_THAT(signedArea(c), WithinAbs(std::numbers::pi * r * r, kTol));
    Vec2 g = centroid(c);
    CHECK_THAT(g.x, WithinAbs(0.0, kTol));
    CHECK_THAT(g.y, WithinAbs(0.0, kTol));
}

TEST_CASE("square area and centroid", "[geometry]") {
    Outline s = squareOutline();
    CHECK_THAT(signedArea(s), WithinAbs(0.125 * 0.125, kTol));
    Vec2 g = centroid(s);
    CHECK_THAT(g.x, WithinAbs(0.0, kTol));
    CHECK_THAT(g.y, WithinAbs(0.0, kTol));
}

TEST_CASE("naca 0012 area and centroid", "[geometry]") {
    // analytic integrals over [0, 1]
    const double c = 0.25, t = 0.12;
    const double i0 = 0.2969 * 2.0 / 3.0 - 0.1260 / 2.0 - 0.3516 / 3.0 + 0.2843 / 4.0 - 0.1036 / 5.0;
    const double i1 = 0.2969 * 2.0 / 5.0 - 0.1260 / 3.0 - 0.3516 / 4.0 + 0.2843 / 5.0 - 0.1036 / 6.0;
    const double area = 2.0 * c * c * 5.0 * t * i0;
    const double xc = c * i1 / i0;

    Outline raw = naca0012Raw(float(c));
    REQUIRE(raw.size() == 200);
    CHECK_THAT(signedArea(raw), WithinAbs(area, kTol));
    Vec2 g = centroid(raw);
    CHECK_THAT(g.x, WithinAbs(xc, kTol));
    CHECK_THAT(g.y, WithinAbs(0.0, kTol));

    // centred on the centroid
    Outline a = airfoilOutline();
    Vec2 ga = centroid(a);
    CHECK_THAT(ga.x, WithinAbs(0.0, kTol));
    CHECK_THAT(ga.y, WithinAbs(0.0, kTol));
    Bounds b = bounds(a);
    CHECK_THAT(b.min.x, WithinAbs(-xc, kTol));
    CHECK_THAT(b.max.x - b.min.x, WithinAbs(c, kTol));
    CHECK(signedArea(a) > 0.0f);  // ccw
}

TEST_CASE("L-shape area and centroid via the drawn-shape path", "[geometry]") {
    // l shape, drawn clockwise
    std::vector<Vec2> v{{0, 0}, {0, 0.3f}, {0.1f, 0.3f}, {0.1f, 0.1f}, {0.2f, 0.1f}, {0.2f, 0}};
    std::vector<Polyline> placed;
    for (size_t i = 0; i + 1 < v.size(); ++i) placed.push_back(line(v[i], v[i + 1]));
    Polyline closing = line(v.back(), v.front());
    REQUIRE(closingValid(placed, closing, 0.001f));
    Outline poly = closedPolygon(placed, closing);
    CHECK(signedArea(poly) > 0.0f);  // now ccw
    CHECK_THAT(signedArea(poly), WithinAbs(0.04, kTol));
    Vec2 g = centroid(poly);
    CHECK_THAT(g.x, WithinAbs(0.075, kTol));
    CHECK_THAT(g.y, WithinAbs(0.125, kTol));
}

TEST_CASE("arc flattening", "[geometry]") {
    Vec2 a{0, 0}, b{1, 0};
    auto l = flattenConnector(a, b, Connector::ArcLeft);
    REQUIRE(l.size() == 25);
    CHECK(l.front() == a);
    CHECK(l.back() == b);
    // bulge peaks at 0.15 mid-arc
    CHECK_THAT(l[12].y, WithinAbs(0.15, 1e-6));
    CHECK_THAT(l[12].x, WithinAbs(0.5, 1e-6));
    auto r = flattenConnector(a, b, Connector::ArcRight);
    CHECK_THAT(r[12].y, WithinAbs(-0.15, 1e-6));
    CHECK(flattenConnector(a, b, Connector::Line).size() == 2);
}

TEST_CASE("hit test with scale and rotation", "[geometry]") {
    Outline sq = squareOutline();  // side 0.125
    Transform2 t{{0.5f, 0.5f}, 2.0f, std::numbers::pi_v<float> / 4.0f};  // side 0.25, 45 deg
    // half-diagonal 0.17678
    CHECK(hitBody(sq, t, {0.5f, 0.5f}));
    CHECK(hitBody(sq, t, {0.5f + 0.17f, 0.5f}));
    CHECK_FALSE(hitBody(sq, t, {0.5f + 0.18f, 0.5f}));
    CHECK(hitBody(sq, t, {0.5f, 0.5f - 0.17f}));
    CHECK_FALSE(hitBody(sq, t, {0.5f, 0.5f - 0.18f}));
    // inside the unrotated square only
    CHECK_FALSE(hitBody(sq, t, {0.5f + 0.12f, 0.5f + 0.12f}));
    CHECK(hitBody(sq, t, {0.5f + 0.08f, 0.5f + 0.08f}));

    Outline af = airfoilOutline();
    Transform2 ta{{1.0f, 0.5f}, 1.5f, std::numbers::pi_v<float> / 2.0f};  // chord points up
    Bounds b = bounds(af);
    // leading edge below
    Vec2 le = ta.apply({b.min.x * 0.98f, 0});
    Vec2 te = ta.apply({b.max.x * 0.98f, 0});
    CHECK(le.y < 0.5f);
    CHECK(hitBody(af, ta, le));
    CHECK(hitBody(af, ta, te));
    CHECK_FALSE(hitBody(af, ta, {1.0f + 0.05f, 0.5f}));  // beyond the thickness
    CHECK_FALSE(hitBody(af, ta, {1.0f, 0.5f + 0.3f}));   // beyond the trailing edge
}

TEST_CASE("rasterised circle area at 512 rows", "[geometry]") {
    Grid g = gridForViewport(1600, 900, 512);
    Outline c = circleOutline();
    std::vector<Vec2> w;
    transformInto(c, {{g.aspect() * 0.25f, 0.5f}, 1.0f, 0.0f}, w);
    Rasterizer r;
    std::vector<std::uint8_t> mask;
    RasterShape s{w, 1};
    r.rasterize(g.nx, g.ny, {&s, 1}, mask);
    size_t count = 0;
    for (auto m : mask) count += m == 1;
    double radiusCells = 0.0625 * g.ny;
    double expect = std::numbers::pi * radiusCells * radiusCells;
    INFO("cells " << count << " vs " << expect);
    CHECK(std::fabs(double(count) - expect) <= 0.01 * expect);
}

TEST_CASE("presets rasterise correctly at every resolution", "[geometry]") {
    // filled if the centre is inside
    struct P {
        const char* name;
        Outline o;
    };
    std::vector<P> presets{{"circle", circleOutline()}, {"square", squareOutline()}, {"airfoil", airfoilOutline()}};
    for (int rows : {256, 384, 512, 768, 1024}) {
        Grid g = gridForViewport(1600, 900, rows);
        for (const P& p : presets) {
            for (float angle : {0.0f, 0.3f, -1.2f}) {
                Transform2 t{{g.aspect() * 0.5f, 0.5f}, 1.3f, angle};
                std::vector<Vec2> w;
                transformInto(p.o, t, w);
                Rasterizer r;
                std::vector<std::uint8_t> mask;
                RasterShape s{w, 7};
                r.rasterize(g.nx, g.ny, {&s, 1}, mask);
                size_t mismatch = 0, filled = 0;
                for (int y = 0; y < g.ny; ++y)
                    for (int x = 0; x < g.nx; ++x) {
                        Vec2 c{(float(x) + 0.5f) / float(g.ny), (float(y) + 0.5f) / float(g.ny)};
                        bool inside = windingNumber(w, c) != 0;
                        bool set = mask[size_t(y) * g.nx + x] == 7;
                        filled += set;
                        mismatch += inside != set;
                    }
                INFO(p.name << " rows " << rows << " angle " << angle << " filled " << filled);
                // edge ties go either way
                CHECK(mismatch <= 2);
                double expect = std::fabs(signedArea(w)) * double(g.ny) * g.ny;
                CHECK(std::fabs(double(filled) - expect) <= 0.03 * expect + 4.0);
            }
        }
    }
}

TEST_CASE("rasteriser keeps boundary cells fluid, draws in order, temp obstacle last", "[geometry]") {
    const int nx = 64, ny = 32;
    // covers the domain
    std::vector<Vec2> big{{-1, -1}, {3, -1}, {3, 2}, {-1, 2}};
    std::vector<Vec2> small{{0.4f, 0.4f}, {0.6f, 0.4f}, {0.6f, 0.6f}, {0.4f, 0.6f}};
    std::vector<Vec2> temp{{0.45f, 0.45f}, {0.55f, 0.45f}, {0.55f, 0.55f}, {0.45f, 0.55f}};
    RasterShape shapes[] = {{big, 1}, {small, 2}, {temp, 255}};
    Rasterizer r;
    std::vector<std::uint8_t> mask;
    r.rasterize(nx, ny, shapes, mask);
    for (int x = 0; x < nx; ++x) {
        CHECK(mask[size_t(x)] == 0);
        CHECK(mask[size_t(ny - 1) * nx + x] == 0);
    }
    for (int y = 0; y < ny; ++y) {
        CHECK(mask[size_t(y) * nx] == 0);
        CHECK(mask[size_t(y) * nx + nx - 1] == 0);
    }
    CHECK(mask[size_t(2) * nx + 2] == 1);
    CHECK(mask[size_t(int(0.42f * ny)) * nx + int(0.42f * ny)] == 2);
    CHECK(mask[size_t(16) * nx + 16] == 255);
}

TEST_CASE("projected height", "[geometry]") {
    Outline sq = squareOutline();
    float a = 0.4f;
    float h = projectedHeight(sq, {{0, 0}, 1.0f, a});
    CHECK_THAT(h, WithinAbs(0.125 * (std::fabs(std::cos(a)) + std::fabs(std::sin(a))), 1e-6));
}
