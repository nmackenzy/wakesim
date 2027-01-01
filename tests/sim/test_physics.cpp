#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "GlContext.h"
#include "SimHarness.h"

using namespace simtest;

namespace {

struct Backend {
    const char* name;
    std::unique_ptr<ISolver> (*make)();
};

std::vector<Backend> backends() {
    std::vector<Backend> b;
#ifdef WAKESIM_HAVE_GL_SOLVER
    b.push_back({"OpenGL", &makeGlSolver});
#endif
#ifdef WAKESIM_HAVE_CUDA
    std::string why;
    if (cudaUsable(why)) b.push_back({"CUDA", &makeCudaSolver});
    else std::printf("cuda backend skipped: %s\n", why.c_str());
#endif
    return b;
}

}

TEST_CASE("strouhal number of the karman preset at 512 rows", "[physics][slow]") {
    REQUIRE_GL();
    for (const Backend& be : backends()) {
        DYNAMIC_SECTION(be.name) {
            Run r(be.make(), 512, kKarman);
            const int total = 100000, sampleEvery = 20, from = 50000;
            // 2 diameters downstream
            const int px = r.circleX() + int(std::lround(2.0f * r.diameterCells()));
            const int py = r.grid.ny / 2;
            std::vector<double> t, v;
            auto t0 = std::chrono::steady_clock::now();
            for (int s = 0; s < total; s += sampleEvery) {
                r.step(sampleEvery);
                if (s + sampleEvery >= from) {
                    t.push_back(double(s + sampleEvery));
                    v.push_back(double(r.cell(px, py).uy));
                }
            }
            double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            double f = frequencyFromCrossings(t, v);
            double st = f * r.diameterCells() / r.preset.u;
            auto [mn, mx] = std::minmax_element(v.begin(), v.end());
            std::printf("[%s] grid %dx%d: St = %.4f (uy range %.5f..%.5f), %.1f s, %.0f MLUPS incl. probes\n",
                        be.name, r.grid.nx, r.grid.ny, st, *mn, *mx, secs,
                        double(total) * r.grid.nx * r.grid.ny / secs / 1e6);
            CHECK(st >= 0.15);
            CHECK(st <= 0.19);
        }
    }
}

TEST_CASE("steady separation bubble does not shed", "[physics][slow]") {
    REQUIRE_GL();
    for (const Backend& be : backends()) {
        DYNAMIC_SECTION(be.name) {
            Run r(be.make(), 512, kBubble);
            const int transient = 100000, window = 30000, sampleEvery = 100;
            r.step(transient);
            const int px = r.circleX() + int(std::lround(2.0f * r.diameterCells()));
            const int py = r.grid.ny / 2;
            double lo = 1e9, hi = -1e9;
            for (int s = 0; s < window; s += sampleEvery) {
                r.step(sampleEvery);
                double uy = r.cell(px, py).uy;
                lo = std::min(lo, uy);
                hi = std::max(hi, uy);
            }
            std::printf("[%s] uy peak-to-peak over last %d steps: %.3g (= %.3g U)\n", be.name, window, hi - lo,
                        (hi - lo) / r.preset.u);
            // shedding would be of order u
            CHECK((hi - lo) < 0.01 * r.preset.u);
        }
    }
}

TEST_CASE("turbulent wake stays finite at every resolution", "[physics][slow]") {
    REQUIRE_GL();
    for (const Backend& be : backends()) {
        for (int rows : {256, 384, 512, 768, 1024}) {
            DYNAMIC_SECTION(be.name << " " << rows) {
                Run r(be.make(), rows, kTurbulent);
                size_t bad = 0;
                for (int chunk = 0; chunk < 5; ++chunk) {
                    r.step(10000);
                    for (const OutputCell& c : r.all())
                        if (!std::isfinite(c.ux) || !std::isfinite(c.uy) || !std::isfinite(c.dye)) ++bad;
                }
                std::printf("[%s] %d rows: %zu non-finite values\n", be.name, rows, bad);
                CHECK(bad == 0);
            }
        }
    }
}

TEST_CASE("slider corners stay finite at every resolution, also after abrupt changes", "[physics][slow]") {
    REQUIRE_GL();
    const Preset corners[] = {{"fast thin", 0.003f, 0.1f}, {"slow thick", 0.1f, 0.004f}, {"fast thick", 0.1f, 0.1f},
                              {"slow thin", 0.003f, 0.004f}};
    for (const Backend& be : backends()) {
        for (int rows : {256, 384, 512, 768, 1024}) {
            DYNAMIC_SECTION(be.name << " " << rows) {
                Run r(be.make(), rows, corners[0]);
                const std::vector<std::uint8_t> circle = circleMask(r.grid);
                const std::vector<std::uint8_t> none(circle.size(), 0);
                size_t bad = 0;
                float fastest = 0.0f;
                for (const Preset& p : corners) {
                    r.solver->setParams({p.u, nuSolver(p.nuSlider, rows), kSmagorinsky, kKickSteps, kKickFrac});
                    for (int k = 0; k < 10; ++k) {  // blinking body
                        r.solver->setMask(k % 2 ? none : circle);
                        r.step(150);
                    }
                    r.solver->setMask(circle);
                    r.step(2500);
                    for (const OutputCell& c : r.all()) {
                        if (!std::isfinite(c.ux) || !std::isfinite(c.uy) || !std::isfinite(c.dye)) ++bad;
                        else fastest = std::max(fastest, std::hypot(c.ux, c.uy));
                    }
                }
                std::printf("[%s] corners %d rows: %zu non-finite, max |u| %.3f\n", be.name, rows, bad, double(fastest));
                CHECK(bad == 0);
                CHECK(fastest <= 0.3001f);
            }
        }
    }
}
