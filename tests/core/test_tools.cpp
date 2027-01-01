#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "model/Model.h"
#include "tools/Tools.h"

using namespace wakesim;
using Catch::Matchers::WithinAbs;

namespace {

constexpr float kPx = 1.0f / 900.0f;  // one pixel at 900 px

Model scene() {
    Model m;
    m.setViewport(1600, 900);
    m.resetAll();
    m.consumeFlowReset();
    m.onFlowReset(m.pendingGrid());
    m.setPixelMetrics(kPx, 1.0f);
    return m;  // one circle
}

Vec2 circleCenter(const Model& m) { return m.bodies()[0].center; }

}

TEST_CASE("idle: press on a body selects and drags", "[tools]") {
    Model m = scene();
    Tools t;
    Vec2 c = circleCenter(m);
    t.press(m, c + Vec2{0.02f, 0.01f});
    CHECK(m.selected() == 0);
    CHECK(t.state(m) == ToolState::Dragging);
    const auto v0 = m.sceneVersion();
    t.move(m, c + Vec2{0.12f, -0.09f});
    CHECK_THAT(m.bodies()[0].center.x, WithinAbs(c.x + 0.10f, 1e-6));  // keeps the grab offset
    CHECK_THAT(m.bodies()[0].center.y, WithinAbs(c.y - 0.10f, 1e-6));
    CHECK(m.sceneVersion() != v0);  // mask rebuilt
    SECTION("clamped to the domain") {
        t.move(m, {-3.0f, 5.0f});
        CHECK(m.bodies()[0].center == Vec2{0.0f, 1.0f});
    }
    t.release(m, m.bodies()[0].center + Vec2{0.02f, 0.01f});
    CHECK(t.state(m) == ToolState::Idle);
    CHECK(m.selected() == 0);
}

TEST_CASE("idle: press on empty fluid holds a temporary obstacle", "[tools]") {
    Model m = scene();
    Tools t;
    m.select(0);
    const std::string re = m.reynolds().text;
    t.press(m, {1.2f, 0.3f});
    CHECK(m.selected() == -1);
    CHECK(t.state(m) == ToolState::Holding);
    REQUIRE(m.tempObstacle());
    CHECK(*m.tempObstacle() == Vec2{1.2f, 0.3f});
    CHECK(m.bodies().size() == 1);  // not listed
    CHECK(m.reynolds().text == re);  // ignored by re
    t.move(m, {1.3f, -0.02f});       // may leave the domain
    CHECK(*m.tempObstacle() == Vec2{1.3f, -0.02f});
    t.release(m, {1.3f, -0.02f});
    CHECK_FALSE(m.tempObstacle());
    CHECK(t.state(m) == ToolState::Idle);
}

TEST_CASE("idle: press outside the domain only deselects", "[tools]") {
    Model m = scene();
    Tools t;
    m.select(0);
    t.press(m, {-0.1f, 0.5f});
    CHECK(m.selected() == -1);
    CHECK(t.state(m) == ToolState::Idle);
    CHECK_FALSE(m.tempObstacle());
}

TEST_CASE("topmost body receives the press", "[tools]") {
    Model m = scene();
    Tools t;
    m.addBody(BodyKind::Square);
    m.moveBody(1, circleCenter(m));  // overlap
    t.press(m, circleCenter(m));
    CHECK(m.selected() == 1);
}

TEST_CASE("a body deleted mid-drag ends the drag", "[tools]") {
    Model m = scene();
    Tools t;
    t.press(m, circleCenter(m));
    m.removeSelected();
    t.move(m, {0.5f, 0.5f});
    CHECK(t.state(m) == ToolState::Idle);
}

TEST_CASE("drawing rules", "[tools]") {
    Model m = scene();
    Tools t;
    m.select(0);

    // chip starts drawing
    m.beginDrawing(Connector::Line);
    CHECK(t.state(m) == ToolState::Drawing);
    CHECK(m.selected() == -1);
    CHECK(m.ghostName() == "Shape");

    // cursor
    CHECK(t.wantsCrosshair(m, {0.5f, 0.5f}, true));
    CHECK_FALSE(t.wantsCrosshair(m, {-0.5f, 0.5f}, true));
    CHECK_FALSE(t.wantsCrosshair(m, {0.5f, 0.5f}, false));

    const auto v0 = m.sceneVersion();
    // click on a body places a vertex
    Vec2 p0 = circleCenter(m);
    t.press(m, p0);
    t.release(m, p0);
    CHECK(m.drawing()->pointCount() == 1);
    CHECK(m.selected() == -1);
    CHECK_FALSE(m.tempObstacle());
    CHECK(t.state(m) == ToolState::Drawing);

    // outside: ignored
    t.press(m, {-0.2f, 0.5f});
    CHECK(m.drawing()->pointCount() == 1);

    // valid placement
    Vec2 p1 = p0 + Vec2{0.2f, 0.0f};
    Vec2 p2 = p0 + Vec2{0.2f, 0.2f};
    t.press(m, p1);
    t.press(m, p2);
    CHECK(m.drawing()->pointCount() == 3);
    // mask untouched
    CHECK(m.sceneVersion() == v0);
    CHECK(m.bodies().size() == 1);

    // crossing rejected
    t.move(m, p0 + Vec2{0.1f, -0.1f});
    auto pv = m.drawPreview();
    CHECK(pv.active);
    CHECK_FALSE(pv.valid);
    CHECK_FALSE(pv.snapping);
    t.press(m, p0 + Vec2{0.1f, -0.1f});
    CHECK(m.drawing()->pointCount() == 3);

    // too short
    t.press(m, p2 + Vec2{2.0f * kPx, 0.0f});
    CHECK(m.drawing()->pointCount() == 3);

    // valid preview
    Vec2 p3 = p0 + Vec2{0.0f, 0.2f};
    t.move(m, p3);
    pv = m.drawPreview();
    CHECK(pv.valid);
    CHECK(pv.points.size() == 2);

    // connector affects only the next segment
    m.setConnector(Connector::ArcLeft);
    pv = m.drawPreview();
    CHECK(pv.points.size() == 25);
    t.press(m, p3);
    REQUIRE(m.drawing()->pointCount() == 4);
    CHECK(m.drawing()->segments()[0].size() == 2);  // unchanged
    CHECK(m.drawing()->segments()[2].size() == 25);

    // snaps near the first vertex
    m.setConnector(Connector::Line);
    t.move(m, p0 + Vec2{5.0f * kPx, 5.0f * kPx});
    pv = m.drawPreview();
    CHECK(pv.snapping);
    CHECK(pv.valid);
    CHECK(pv.points.back() == p0);

    // done enabled
    CHECK(m.canFinishDrawing());

    // click to close
    t.press(m, p0 + Vec2{5.0f * kPx, 5.0f * kPx});
    CHECK_FALSE(m.drawing());
    REQUIRE(m.bodies().size() == 2);
    CHECK(m.bodies()[1].kind == BodyKind::Shape);
    CHECK(m.selected() == 1);
    CHECK(t.state(m) == ToolState::Idle);
    CHECK(m.reynolds().text == "N/A");
    // centred, ccw
    CHECK(signedArea(m.bodies()[1].outline) > 0.0f);
    Vec2 cg = centroid(m.bodies()[1].outline);
    CHECK_THAT(cg.x, WithinAbs(0.0, 1e-5));
    CHECK_THAT(cg.y, WithinAbs(0.0, 1e-5));
}

TEST_CASE("done with an invalid closing segment is refused", "[tools]") {
    Model m = scene();
    Tools t;
    m.beginDrawing(Connector::Line);
    // closing crosses the middle
    Vec2 o{1.0f, 0.3f};
    t.press(m, o);
    t.press(m, o + Vec2{0.2f, 0.0f});
    t.press(m, o + Vec2{0.0f, 0.2f});
    t.press(m, o + Vec2{0.2f, 0.2f});
    REQUIRE(m.drawing()->pointCount() == 4);
    CHECK_FALSE(m.canFinishDrawing());
    CHECK_FALSE(m.finishDrawing());
    CHECK(m.drawing());
    // click close fails too
    t.press(m, o + Vec2{3.0f * kPx, 0.0f});
    CHECK(m.drawing()->pointCount() == 4);
    // under 3 vertices
    m.cancelDrawing();
    m.beginDrawing(Connector::Line);
    t.press(m, o);
    t.press(m, o + Vec2{0.2f, 0.0f});
    CHECK_FALSE(m.canFinishDrawing());
}

TEST_CASE("done finishes with the active connector", "[tools]") {
    Model m = scene();
    Tools t;
    m.beginDrawing(Connector::Line);
    Vec2 o{1.0f, 0.3f};
    t.press(m, o);
    t.press(m, o + Vec2{0.2f, 0.0f});
    t.press(m, o + Vec2{0.2f, 0.2f});
    m.setConnector(Connector::ArcRight);
    REQUIRE(m.canFinishDrawing());
    REQUIRE(m.finishDrawing());
    REQUIRE(m.bodies().size() == 2);
    // 2 + 24 points
    CHECK(m.bodies()[1].outline.size() == 26);
    CHECK(m.selected() == 1);
}

TEST_CASE("cancel triggers and drawing-time key rules", "[tools]") {
    Model m = scene();
    Tools t;
    m.beginDrawing(Connector::Line);
    t.press(m, {1.0f, 0.3f});
    SECTION("cancel (esc, cancel button, ghost x, panel control) removes drawing and ghost") {
        m.cancelDrawing();
        CHECK_FALSE(m.drawing());
        CHECK(t.state(m) == ToolState::Idle);
        CHECK(m.bodies().size() == 1);
        CHECK(m.ghostName() == "Shape");
    }
    SECTION("delete has no effect while drawing") {
        m.select(0);
        m.removeSelected();
        CHECK(m.bodies().size() == 1);
    }
    SECTION("clear all cancels the drawing") {
        m.clearAll();
        CHECK_FALSE(m.drawing());
        CHECK(m.reynolds().text == "N/A");
    }
    SECTION("presets cancel the drawing") {
        m.applyRegime(Regime::Bubble);
        CHECK_FALSE(m.drawing());
    }
}

TEST_CASE("chips are disabled at the body limit", "[tools]") {
    Model m = scene();
    for (int i = 0; i < 300; ++i) m.addBody(BodyKind::Square);
    m.beginDrawing(Connector::Line);
    CHECK_FALSE(m.drawing());
}
