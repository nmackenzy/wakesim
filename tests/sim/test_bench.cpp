// throughput, run with "[.bench]"
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "GlContext.h"
#include "SimHarness.h"

using namespace simtest;

namespace {

// readback forces completion
double timeSteps(Run& r, int n) {
    r.cell(0, 0);
    auto t0 = std::chrono::steady_clock::now();
    r.step(n);
    r.cell(0, 0);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

void bench(const char* name, std::unique_ptr<ISolver> (*make)(), int rows) {
    Run r(make(), rows, kKarman);
    r.step(2000);  // warm up
    const int n = 4000;
    std::vector<double> m;
    for (int k = 0; k < 5; ++k) m.push_back(double(n) * r.grid.nx * r.grid.ny / timeSteps(r, n) / 1e6);
    std::sort(m.begin(), m.end());
    std::printf("[%s] %dx%d: median %.0f MLUPS (min %.0f, max %.0f)\n", name, r.grid.nx, r.grid.ny, m[2], m[0], m[4]);
}

}

TEST_CASE("solver throughput", "[.bench]") {
    REQUIRE_GL();
    for (int rows : {512, 1024}) {
#ifdef WAKESIM_HAVE_GL_SOLVER
        bench("OpenGL", &makeGlSolver, rows);
#endif
#ifdef WAKESIM_HAVE_CUDA
        std::string why;
        if (cudaUsable(why)) bench("CUDA", &makeCudaSolver, rows);
        else std::printf("cuda skipped: %s\n", why.c_str());
#endif
    }
}
