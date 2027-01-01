#include "SimHarness.h"

#include <numeric>

#include "geometry/Rasterize.h"
#include "geometry/Shapes.h"

namespace simtest {

std::vector<std::uint8_t> circleMask(Grid g) {
    std::vector<Vec2> world;
    transformInto(circleOutline(), {{g.aspect() * 0.25f, 0.5f}, 1.0f, 0.0f}, world);
    RasterShape shape{world, 1};
    std::vector<std::uint8_t> m;
    Rasterizer().rasterize(g.nx, g.ny, {&shape, 1}, m);
    return m;
}

Run::Run(std::unique_ptr<ISolver> s, int rows, Preset p) : grid(testGrid(rows)), solver(std::move(s)), preset(p) {
    glCreateBuffers(1, &out);
    glNamedBufferStorage(out, GLsizeiptr(size_t(grid.nx) * grid.ny * sizeof(OutputCell)), nullptr,
                         GL_DYNAMIC_STORAGE_BIT);
    solver->reset({grid.nx, grid.ny}, out);
    auto mask = circleMask(grid);
    solver->setMask(mask);
    solver->setParams({p.u, nuSolver(p.nuSlider, grid.ny), kSmagorinsky, kKickSteps, kKickFrac});
}

Run::~Run() {
    solver.reset();
    glDeleteBuffers(1, &out);
}

OutputCell Run::cell(int x, int y) {
    solver->publish();
    OutputCell c{};
    glGetNamedBufferSubData(out, GLintptr((size_t(y) * grid.nx + x) * sizeof(OutputCell)), sizeof(OutputCell), &c);
    return c;
}

std::vector<OutputCell> Run::all() {
    solver->publish();
    std::vector<OutputCell> v(size_t(grid.nx) * grid.ny);
    glGetNamedBufferSubData(out, 0, GLsizeiptr(v.size() * sizeof(OutputCell)), v.data());
    return v;
}

double frequencyFromCrossings(const std::vector<double>& t, const std::vector<double>& v) {
    if (v.size() < 3) return 0.0;
    double mean = std::accumulate(v.begin(), v.end(), 0.0) / double(v.size());
    std::vector<double> cross;
    for (size_t i = 1; i < v.size(); ++i) {
        double a = v[i - 1] - mean, b = v[i] - mean;
        if (a < 0.0 && b >= 0.0) cross.push_back(t[i - 1] + (t[i] - t[i - 1]) * (-a / (b - a)));
    }
    if (cross.size() < 2) return 0.0;
    return double(cross.size() - 1) / (cross.back() - cross.front());
}

}
