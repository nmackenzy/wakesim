#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <numbers>
#include <string>
#include <vector>

#include "model/Model.h"
#include "model/Naming.h"

using namespace wakesim;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace {

Model freshModel() {
    Model m;
    m.setViewport(1600, 900);
    m.resetAll();
    m.consumeFlowReset();
    m.onFlowReset(m.pendingGrid());
    return m;
}

std::vector<std::string> names(const Model& m) {
    std::vector<std::string> v;
    for (size_t i = 0; i < m.bodies().size(); ++i) v.push_back(bodyName(m.bodies(), i));
    return v;
}

}

TEST_CASE("naming renumbers after deletions", "[model]") {
    Model m = freshModel();
    m.addBody(BodyKind::Circle);
    m.addBody(BodyKind::Square);
    m.addBody(BodyKind::Circle);
    m.addBody(BodyKind::Airfoil);
    m.addBody(BodyKind::Square);
    CHECK(names(m) == std::vector<std::string>{"Circle", "Circle 2", "Square", "Circle 3", "Airfoil", "Square 2"});

    m.removeBody(0);
    CHECK(names(m) == std::vector<std::string>{"Circle", "Square", "Circle 2", "Airfoil", "Square 2"});
    m.removeBody(1);
    CHECK(names(m) == std::vector<std::string>{"Circle", "Circle 2", "Airfoil", "Square"});
    m.removeBody(2);
    CHECK(names(m) == std::vector<std::string>{"Circle", "Circle 2", "Square"});

    SECTION("ghost entry is named after the shape it will become") {
        CHECK(m.ghostName() == "Shape");
        m.beginDrawing(Connector::Line);
        m.setPixelMetrics(1.0f / 900.0f, 1.0f);
        m.drawClick({0.2f, 0.2f});
        m.drawClick({0.3f, 0.2f});
        m.drawClick({0.3f, 0.3f});
        REQUIRE(m.finishDrawing());
        CHECK(m.ghostName() == "Shape 2");
        CHECK(names(m).back() == "Shape");
    }
}

TEST_CASE("viscosity scaling keeps re across resolutions", "[model]") {
    for (const RegimePreset& p : kRegimes) {
        float re[3];
        int k = 0;
        for (int rows : {256, 512, 1024}) {
            Model m = freshModel();
            m.applyRegime(p.regime);
            m.setRows(rows);
            ReReadout r = m.reynolds();
            REQUIRE(r.valid);
            re[k++] = r.value;
            // viscosity floor
            CHECK_THAT(m.solverNu(), WithinRel(std::max(p.nuSlider * float(rows) / 512.0f, 0.0025f), 1e-6f));
        }
        INFO(p.name);
        const bool floorAt256 = p.nuSlider * 256.0f / 512.0f < 0.0025f;
        CHECK_THAT(re[1], WithinRel(re[2], 1e-5f));
        CHECK_THAT(re[1], WithinRel(float(p.targetRe), 0.01f));  // within 1%
        if (floorAt256) {
            // floor gives ~960
            CHECK(re[0] < re[1]);
            CHECK_THAT(re[0], WithinAbs(960.0, 1.0));
        } else {
            CHECK_THAT(re[0], WithinRel(re[1], 1e-5f));
        }
    }
}

TEST_CASE("re readout per body kind", "[model]") {
    Model m = freshModel();
    CHECK(m.reynolds().text == "100");
    m.addBody(BodyKind::Square);
    CHECK(m.reynolds().text == "N/A");
    m.removeBody(0);
    // 45 deg: 0.125 * sqrt(2)
    m.setBodyAngle(0, std::numbers::pi_v<float> / 4.0f);
    CHECK_THAT(m.reynolds().value, WithinRel(100.0f * std::sqrt(2.0f), 1e-4f));
    m.clearAll();
    CHECK(m.reynolds().text == "N/A");
    m.addBody(BodyKind::Airfoil);
    CHECK_THAT(m.reynolds().value, WithinRel(200.0f, 1e-5f));
    m.applyRegime(Regime::Creeping);
    CHECK(m.reynolds().text == "5.0");
    CHECK(formatRe(240.4f, true) == "\xE2\x89\x88 240");
    SECTION("temporary obstacle does not count") {
        m.setTempObstacle({0.5f, 0.5f});
        CHECK(m.reynolds().valid);
    }
}

TEST_CASE("defaults, presets and reset", "[model]") {
    Model m = freshModel();
    REQUIRE(m.bodies().size() == 1);
    CHECK(m.bodies()[0].kind == BodyKind::Circle);
    CHECK_THAT(m.bodies()[0].center.x, WithinAbs(m.domainAspect() * 0.25f, 1e-6));
    CHECK(m.sim().rows == 512);
    CHECK(m.sim().stepsPerFrame == 8);
    CHECK(m.mode() == ViewMode::Vorticity);

    m.addBody(BodyKind::Square);
    CHECK_THAT(m.bodies()[1].center.x, WithinAbs(m.domainAspect() * 0.5f, 1e-6));
    m.setInflow(0.05f);
    m.setColor(ColorSlot::Dye, {0, 1, 0});
    m.setMode(ViewMode::Dye);
    m.setRows(768);
    m.applyRegime(Regime::Turbulent);
    CHECK(m.bodies().size() == 1);
    CHECK(m.sim().u == 0.075f);
    CHECK(m.consumeFlowReset());
    m.requestBackend(Backend::OpenGL);
    m.resetAll();
    CHECK(m.sim().rows == 512);
    CHECK(m.sim().u == kDefaultInflow);
    CHECK(m.mode() == ViewMode::Vorticity);
    CHECK(m.colors().dye == hexColor(0xff4fa3));
    CHECK(m.consumeFlowReset());
}

TEST_CASE("selection, deletion and limits", "[model]") {
    Model m = freshModel();
    m.addBody(BodyKind::Square);
    CHECK(m.selected() == 1);
    m.select(0);
    m.removeBody(1);
    CHECK(m.selected() == 0);
    m.removeSelected();
    CHECK(m.bodies().empty());
    CHECK(m.selected() == -1);
    for (int i = 0; i < 300; ++i) m.addBody(BodyKind::Circle);
    CHECK(m.bodies().size() == 254);
    CHECK(m.atBodyLimit());
    m.beginDrawing(Connector::Line);
    CHECK_FALSE(m.drawing().has_value());
}

TEST_CASE("body edits select the body and clamp", "[model]") {
    Model m = freshModel();
    m.addBody(BodyKind::Square);
    m.select(-1);
    m.deselect();
    m.setBodyScale(0, 10.0f);
    CHECK(m.selected() == 0);
    CHECK(m.bodies()[0].scale == kMaxBodyScale);
    m.setBodyColor(1, {1, 0, 0});
    CHECK(m.selected() == 1);
    m.moveBody(1, {-5, 7});
    CHECK(m.bodies()[1].center == Vec2{0, 1});
    m.setBodyAngle(1, 3.0f * std::numbers::pi_v<float> / 2.0f);
    CHECK_THAT(m.bodies()[1].angle, WithinAbs(-std::numbers::pi / 2.0, 1e-5));
}

TEST_CASE("flow reset keeps bodies, moves outside centres inside", "[model]") {
    Model m = freshModel();
    m.addBody(BodyKind::Square);
    m.moveBody(1, {1.7f, 0.5f});  // near the right edge
    m.setViewport(1000, 900);     // narrower
    m.requestFlowReset();
    CHECK(m.consumeFlowReset());
    Grid g = m.pendingGrid();
    m.onFlowReset(g);
    CHECK(m.bodies().size() == 2);
    CHECK(m.bodies()[1].center.x <= g.aspect());
    CHECK_THAT(m.bodies()[0].center.x, WithinAbs(0.25f * 1600.0f / 900.0f, 1e-2));  // kept its position
}

TEST_CASE("single step only while paused", "[model]") {
    Model m = freshModel();
    m.requestStep();
    CHECK_FALSE(m.consumeStepRequest());
    m.toggleRun();
    m.requestStep();
    CHECK(m.consumeStepRequest());
}

TEST_CASE("non-finite inputs are ignored", "[model]") {
    Model m = freshModel();
    const float bad[] = {std::nanf(""), INFINITY, -INFINITY};
    for (float v : bad) {
        m.setInflow(v);
        m.setViscosity(v);
        m.setBodyScale(0, v);
        m.setBodyAngle(0, v);
        m.moveBody(0, {v, 0.5f});
        CHECK(m.sim().u == kDefaultInflow);
        CHECK(m.sim().nuSlider == kDefaultNu);
        CHECK(m.bodies()[0].scale == 1.0f);
        CHECK(m.bodies()[0].angle == 0.0f);
        CHECK(std::isfinite(m.bodies()[0].center.x));
        CHECK(m.reynolds().text == "100");
    }
}

TEST_CASE("gpu preference value keeps other entries", "[model][gpu]") {
    CHECK(parseGpuPreference("") == kGpuPrefAuto);
    CHECK(parseGpuPreference("GpuPreference=1;") == kGpuPrefPowerSaving);
    CHECK(parseGpuPreference("SwapEffectUpgradeEnable=1;GpuPreference=2;") == kGpuPrefHighPerformance);
    CHECK(parseGpuPreference("gpupreference=2;") == kGpuPrefHighPerformance);
    CHECK(parseGpuPreference("GpuPreference=0;") == kGpuPrefAuto);
    CHECK(parseGpuPreference("GpuPreference=7;") == kGpuPrefAuto);
    CHECK(parseGpuPreference("AppStatus=0;") == kGpuPrefAuto);

    CHECK(withGpuPreference("", 2) == "GpuPreference=2;");
    CHECK(withGpuPreference("GpuPreference=1;", 2) == "GpuPreference=2;");
    CHECK(withGpuPreference("GpuPreference=2;", 0).empty());  // auto deletes
    CHECK(withGpuPreference("", 0).empty());
    CHECK(withGpuPreference("SwapEffectUpgradeEnable=1;GpuPreference=2;", 1) ==
          "GpuPreference=1;SwapEffectUpgradeEnable=1;");
    CHECK(withGpuPreference("SwapEffectUpgradeEnable=1;GpuPreference=2;", 0) == "SwapEffectUpgradeEnable=1;");
    CHECK(withGpuPreference("GpuPreference=2", 1) == "GpuPreference=1;");
}

TEST_CASE("gpu requests only for listed, selectable, different choices", "[model][gpu]") {
    Model m = freshModel();
    m.requestGpu(-1);
    CHECK_FALSE(m.consumeGpuRequest());  // already auto
    m.requestGpu(0);
    CHECK_FALSE(m.consumeGpuRequest());

    std::vector<GpuAdapter> a = {{"Intel", kGpuPrefPowerSaving, ""},
                                 {"NVIDIA", kGpuPrefHighPerformance, ""},
                                 {"Third", kGpuPrefAuto, "cannot"}};
    m.setGpuAdapters(a, -1);
    CHECK(m.gpu().listed);
    CHECK(m.gpu().choice == -1);
    m.requestGpu(-1);
    CHECK_FALSE(m.consumeGpuRequest());  // already current
    m.requestGpu(2);
    CHECK_FALSE(m.consumeGpuRequest());  // not selectable
    m.requestGpu(3);
    CHECK_FALSE(m.consumeGpuRequest());  // out of range
    m.requestGpu(1);
    auto r = m.consumeGpuRequest();
    REQUIRE(r);
    CHECK(*r == 1);
    CHECK_FALSE(m.consumeGpuRequest());  // consumed once

    m.setGpuAdapters(a, 0);
    m.requestGpu(-1);
    r = m.consumeGpuRequest();
    REQUIRE(r);
    CHECK(*r == -1);
    m.setGpuAdapters(a, 9);
    CHECK(m.gpu().choice == -1);  // unknown shows as auto

    m.onGpuResult("failed");
    m.resetAll();  // keeps gpu state
    CHECK(m.gpu().error == "failed");
    CHECK(m.gpu().listed);
}
