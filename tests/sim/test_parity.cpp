// backends agree statistically, not bit for bit
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "GlContext.h"
#include "SimHarness.h"

using namespace simtest;

#if defined(WAKESIM_HAVE_CUDA) && defined(WAKESIM_HAVE_GL_SOLVER)

namespace {

struct WakeStats {
    double st = 0.0;        // strouhal
    double uyRms = 0.0;     // probe rms
    double flux = 0.0;      // wake momentum flux
    double uxMean = 0.0;    // probe mean
};

// 100k steps, second half sampled
WakeStats karmanStats(std::unique_ptr<ISolver> solver) {
    Run r(std::move(solver), 512, kKarman);
    const int total = 100000, sampleEvery = 20, from = 50000, lineEvery = 1000;
    const double d = r.diameterCells(), u = r.preset.u;
    const int px = r.circleX() + int(std::lround(2.0 * d));
    const int py = r.grid.ny / 2;
    const int lineX = r.circleX() + int(std::lround(5.0 * d));
    std::vector<double> t, v;
    double uxSum = 0.0, fluxSum = 0.0;
    int lines = 0;
    for (int s = 0; s < total; s += sampleEvery) {
        r.step(sampleEvery);
        const int now = s + sampleEvery;
        if (now < from) continue;
        if (now % lineEvery == 0) {
            // not drag, no pressure output
            auto all = r.all();
            double sum = 0.0;
            for (int y = 1; y < r.grid.ny - 1; ++y) {
                double ux = all[size_t(y) * r.grid.nx + lineX].ux;
                sum += ux * (u - ux);
            }
            fluxSum += sum / (u * u * d);
            ++lines;
        }
        OutputCell c = r.cell(px, py);
        t.push_back(double(now));
        v.push_back(double(c.uy));
        uxSum += c.ux;
    }
    WakeStats w;
    w.st = frequencyFromCrossings(t, v) * d / u;
    double sq = 0.0;
    for (double x : v) sq += x * x;
    w.uyRms = std::sqrt(sq / double(v.size())) / u;
    w.uxMean = uxSum / double(v.size()) / u;
    w.flux = fluxSum / double(lines);
    return w;
}

struct BubbleStats {
    double peakToPeak = 0.0;  // last 30k steps
    double recirc = 0.0;      // recirculation length
    std::vector<OutputCell> field;
};

// 100k transient, 30k window
BubbleStats bubbleStats(std::unique_ptr<ISolver> solver) {
    Run r(std::move(solver), 512, kBubble);
    r.step(100000);
    const double d = r.diameterCells();
    const int px = r.circleX() + int(std::lround(2.0 * d));
    const int py = r.grid.ny / 2;
    double lo = 1e9, hi = -1e9;
    for (int k = 0; k < 300; ++k) {
        r.step(100);
        double uy = r.cell(px, py).uy;
        lo = std::min(lo, uy);
        hi = std::max(hi, uy);
    }
    BubbleStats b;
    b.peakToPeak = (hi - lo) / r.preset.u;
    b.field = r.all();
    // last reversed cell, interpolated
    const int rear = r.circleX() + int(std::ceil(0.5 * d));
    int x = rear;
    while (x < r.grid.nx - 1 && b.field[size_t(py) * r.grid.nx + x].id != 0.0f) ++x;
    const int start = x;
    double xr = start;
    for (; x < r.grid.nx - 1; ++x) {
        double a = b.field[size_t(py) * r.grid.nx + x].ux, c = b.field[size_t(py) * r.grid.nx + x + 1].ux;
        if (a < 0.0 && c >= 0.0) {
            xr = x + (-a / (c - a));
            break;
        }
    }
    b.recirc = (xr - (r.circleX() + 0.5 * d)) / d;
    return b;
}

}

TEST_CASE("karman wake statistics agree at Re 100", "[parity][slow]") {
    REQUIRE_GL();
    std::string why;
    if (!cudaUsable(why)) SKIP("no usable cuda device: " << why);
    WakeStats g = karmanStats(makeGlSolver());
    WakeStats c = karmanStats(makeCudaSolver());
    std::printf("karman  OpenGL: St %.4f  uy rms %.4f U  ux mean %.4f U  flux %.4f U^2 D\n", g.st, g.uyRms,
                g.uxMean, g.flux);
    std::printf("karman  CUDA:   St %.4f  uy rms %.4f U  ux mean %.4f U  flux %.4f U^2 D\n", c.st, c.uyRms,
                c.uxMean, c.flux);
    // each backend
    CHECK(g.st >= 0.15);
    CHECK(g.st <= 0.19);
    CHECK(c.st >= 0.15);
    CHECK(c.st <= 0.19);
    // agreement
    CHECK(std::fabs(g.st - c.st) <= 0.005);
    CHECK(std::fabs(g.uyRms - c.uyRms) <= 0.05 * g.uyRms);
    CHECK(std::fabs(g.uxMean - c.uxMean) <= 0.02);
    CHECK(std::fabs(g.flux - c.flux) <= 0.02 * std::fabs(g.flux));
}

TEST_CASE("steady separation bubble agrees", "[parity][slow]") {
    REQUIRE_GL();
    std::string why;
    if (!cudaUsable(why)) SKIP("no usable cuda device: " << why);
    BubbleStats g = bubbleStats(makeGlSolver());
    BubbleStats c = bubbleStats(makeCudaSolver());
    REQUIRE(g.field.size() == c.field.size());
    double maxDu = 0.0, sumDu2 = 0.0;
    size_t idMismatch = 0;
    for (size_t i = 0; i < g.field.size(); ++i) {
        double du = std::hypot(double(g.field[i].ux) - c.field[i].ux, double(g.field[i].uy) - c.field[i].uy);
        maxDu = std::max(maxDu, du);
        sumDu2 += du * du;
        idMismatch += g.field[i].id != c.field[i].id;
    }
    const double u = kBubble.u, rmsDu = std::sqrt(sumDu2 / double(g.field.size()));
    std::printf("bubble  OpenGL: p2p %.3g U  recirculation %.4f D\n", g.peakToPeak, g.recirc);
    std::printf("bubble  CUDA:   p2p %.3g U  recirculation %.4f D\n", c.peakToPeak, c.recirc);
    std::printf("bubble  field difference: rms %.3g U, max %.3g U\n", rmsDu / u, maxDu / u);
    CHECK(idMismatch == 0);
    // no shedding
    CHECK(g.peakToPeak < 0.01);
    CHECK(c.peakToPeak < 0.01);
    // same steady state
    CHECK(g.recirc > 0.0);
    CHECK(std::fabs(g.recirc - c.recirc) <= 0.02 * g.recirc);
    CHECK(rmsDu < 1e-3 * u);
    CHECK(maxDu < 1e-2 * u);
}

TEST_CASE("cuda mask edits refill cells and stay in step with opengl", "[parity]") {
    REQUIRE_GL();
    std::string why;
    if (!cudaUsable(why)) SKIP("no usable cuda device: " << why);
    // move the body mid-run
    Run gl(makeGlSolver(), 256, kBubble);
    Run cu(makeCudaSolver(), 256, kBubble);
    gl.step(500);
    cu.step(500);
    std::vector<std::uint8_t> m(size_t(gl.grid.nx) * gl.grid.ny, 0);
    for (int y = 100; y < 140; ++y)
        for (int x = 150; x < 170; ++x) m[size_t(y) * gl.grid.nx + x] = 1;
    gl.solver->setMask(m);
    cu.solver->setMask(m);
    gl.step(500);
    cu.step(500);
    auto a = gl.all();
    auto b = cu.all();
    double sumDu2 = 0.0, sumDye = 0.0;
    size_t solidWrong = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        double du = std::hypot(double(a[i].ux) - b[i].ux, double(a[i].uy) - b[i].uy);
        sumDu2 += du * du;
        sumDye += std::fabs(double(a[i].dye) - b[i].dye);
        if (m[i] != 0 && (b[i].ux != 0.0f || b[i].uy != 0.0f || b[i].dye != 0.0f || b[i].id != 1.0f)) ++solidWrong;
    }
    const double rmsDu = std::sqrt(sumDu2 / double(a.size())), meanDye = sumDye / double(a.size());
    std::printf("mask edit: rms |du| = %.3g U, mean |dye| = %.3g, solid cells wrong = %zu\n", rmsDu / kBubble.u, meanDye,
                solidWrong);
    CHECK(solidWrong == 0);
    CHECK(rmsDu < 1e-3 * kBubble.u);
    CHECK(meanDye < 1e-3);
}

#endif
