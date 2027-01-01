#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "model/Units.h"

using namespace wakesim;
using Catch::Matchers::WithinAbs;

TEST_CASE("grid follows viewport aspect, clamped and capped") {
    CHECK(gridForViewport(1600, 900, 512) == Grid{910, 512});
    CHECK(gridForViewport(900, 1600, 512) == Grid{512, 512});   // clamped to 1
    CHECK(gridForViewport(5000, 1000, 256) == Grid{1024, 256}); // clamped to 4
    CHECK(gridForViewport(3000, 1000, 1024) == Grid{2048, 1024}); // width capped
}

TEST_CASE("field rect fills height and letterboxes when capped") {
    PixelRect r = fieldRect(910.0f / 512.0f, 1600, 900);
    CHECK_THAT(r.h, WithinAbs(900, 1e-3));
    CHECK_THAT(r.w, WithinAbs(1599.6, 0.1));
    PixelRect l = fieldRect(2.0f, 3000, 1000);
    CHECK_THAT(l.w, WithinAbs(2000, 1e-3));
    CHECK_THAT(l.x, WithinAbs(500, 1e-3));
    PixelRect t = fieldRect(1.0f, 600, 1000);  // fit width
    CHECK_THAT(t.w, WithinAbs(600, 1e-3));
    CHECK_THAT(t.y, WithinAbs(200, 1e-3));
}

TEST_CASE("view map round trip with y flip") {
    ViewMap m = ViewMap::make({100, 0, 1600, 900});
    Vec2 s = m.toScreen({0.5f, 0.25f});
    CHECK_THAT(s.x, WithinAbs(100 + 450, 1e-3));
    CHECK_THAT(s.y, WithinAbs(900 - 225, 1e-3));
    Vec2 w = m.toWorld(s);
    CHECK_THAT(w.x, WithinAbs(0.5, 1e-6));
    CHECK_THAT(w.y, WithinAbs(0.25, 1e-6));
}
