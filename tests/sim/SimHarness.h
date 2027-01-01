#pragma once
#include <glad/gl.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "ISolver.h"
#include "model/Units.h"

namespace simtest {

using namespace wakesim;

struct Preset {
    const char* name;
    float nuSlider;
    float u;
};
inline constexpr Preset kCreeping{"creeping", 0.06f, 0.00469f};
inline constexpr Preset kBubble{"bubble", 0.04f, 0.01875f};
inline constexpr Preset kKarman{"karman", 0.02f, 0.03125f};
inline constexpr Preset kTurbulent{"turbulent", 0.0048f, 0.075f};

// default 16:9
inline Grid testGrid(int rows) { return gridForViewport(1600.0f, 900.0f, rows); }

std::vector<std::uint8_t> circleMask(Grid g);

struct Run {
    Grid grid;
    GLuint out = 0;
    std::unique_ptr<ISolver> solver;
    Preset preset;

    Run(std::unique_ptr<ISolver> s, int rows, Preset p);
    ~Run();
    void step(int n) { solver->step(n); }
    OutputCell cell(int x, int y);  // publishes first
    std::vector<OutputCell> all();
    float diameterCells() const { return 0.125f * float(grid.ny); }
    int circleX() const { return int(std::lround(grid.aspect() * 0.25f * float(grid.ny))); }
};

// from upward zero crossings
double frequencyFromCrossings(const std::vector<double>& t, const std::vector<double>& v);

}
