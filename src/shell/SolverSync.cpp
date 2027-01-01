#include "SolverSync.h"

#include <exception>

#include "Backends.h"

namespace wakesim {

SimParams SolverSync::params(const Model& m) const {
    return {m.sim().u, nuSolver(m.sim().nuSlider, grid_.ny), kSmagorinsky, kKickSteps, kKickFrac};
}

void SolverSync::rebuildMask(const Model& m) {
    const auto& bodies = m.bodies();
    const size_t count = bodies.size() + (m.tempObstacle() ? 1 : 0);
    if (world_.size() < count) world_.resize(count);
    shapes_.clear();
    for (size_t i = 0; i < bodies.size(); ++i) {
        transformInto(bodies[i].outline, bodies[i].transform(), world_[i]);
        shapes_.push_back({world_[i], std::uint8_t(i + 1)});  // list index + 1
    }
    if (m.tempObstacle()) {
        std::vector<Vec2>& w = world_[bodies.size()];
        transformInto(m.tempOutline(), {*m.tempObstacle(), 1.0f, 0.0f}, w);
        shapes_.push_back({w, kTempObstacleId});  // on top
    }
    rast_.rasterize(grid_.nx, grid_.ny, shapes_, mask_);
}

void SolverSync::switchBackend(Model& m, std::unique_ptr<ISolver>& solver, FieldRenderer& r, Backend b) {
    // start the new backend, then drop the old
    try {
        std::unique_ptr<ISolver> next = createSolver(b);
        Grid g = m.pendingGrid();
        m.onFlowReset(g);
        grid_ = g;
        std::uint32_t buf = r.resize(g.nx, g.ny);
        next->reset({g.nx, g.ny}, buf);
        rebuildMask(m);
        next->setMask(mask_);
        next->setParams(params(m));
        solver.swap(next);
        next.reset();       // unregister before the buffer goes
        r.releaseRetired();
        sceneSeen_ = m.sceneVersion();
        paramsSeen_ = m.paramsVersion();
        m.onBackendResult(b, "");
    } catch (const std::exception& e) {
        // stay on opengl
        if (m.backend().active != Backend::OpenGL) solver = createSolver(Backend::OpenGL);
        r.releaseRetired();
        m.onBackendResult(Backend::OpenGL, e.what());
        m.requestFlowReset();
    }
}

SolverSync::Result SolverSync::sync(Model& m, std::unique_ptr<ISolver>& solver, FieldRenderer& r) {
    Result res;
    if (auto b = m.consumeBackendRequest(); b && (*b != m.backend().active || !m.backend().switchError.empty())) {
        m.consumeFlowReset();  // switch already restarts
        switchBackend(m, solver, r, *b);
        res.reset = true;
    }
    if (m.consumeFlowReset()) {
        Grid g = m.pendingGrid();
        m.onFlowReset(g);
        grid_ = g;
        std::uint32_t buf = r.resize(g.nx, g.ny);
        solver->reset({g.nx, g.ny}, buf);
        r.releaseRetired();
        rebuildMask(m);
        solver->setMask(mask_);
        solver->setParams(params(m));
        sceneSeen_ = m.sceneVersion();
        paramsSeen_ = m.paramsVersion();
        res.reset = true;
    }
    if (m.sceneVersion() != sceneSeen_) {
        rebuildMask(m);
        solver->setMask(mask_);
        sceneSeen_ = m.sceneVersion();
        res.maskChanged = true;
    }
    if (m.paramsVersion() != paramsSeen_) {
        solver->setParams(params(m));
        paramsSeen_ = m.paramsVersion();
    }
    if (m.paletteVersion() != paletteSeen_) {
        const Color grey = kDefaultBodyColor;
        palette_.fill({grey[0], grey[1], grey[2], 1.0f});
        const auto& bodies = m.bodies();
        for (size_t i = 0; i < bodies.size(); ++i)
            palette_[i + 1] = {bodies[i].color[0], bodies[i].color[1], bodies[i].color[2], 1.0f};
        palette_[kTempObstacleId] = {grey[0], grey[1], grey[2], 1.0f};
        r.setPalette(palette_);
        paletteSeen_ = m.paletteVersion();
    }
    return res;
}

}
