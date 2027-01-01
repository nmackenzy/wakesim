#pragma once
// pushes model changes to solver and renderer
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "FieldRenderer.h"
#include "ISolver.h"
#include "geometry/Rasterize.h"
#include "model/Model.h"

namespace wakesim {

class SolverSync {
public:
    struct Result {
        bool reset = false;
        bool maskChanged = false;
    };

    Result sync(Model& m, std::unique_ptr<ISolver>& solver, FieldRenderer& r);

    Grid grid() const { return grid_; }

private:
    void rebuildMask(const Model& m);
    SimParams params(const Model& m) const;
    void switchBackend(Model& m, std::unique_ptr<ISolver>& solver, FieldRenderer& r, Backend b);

    Grid grid_{};
    Rasterizer rast_;
    std::vector<std::uint8_t> mask_;            // reused
    std::vector<std::vector<Vec2>> world_;      // reused
    std::vector<RasterShape> shapes_;
    std::uint64_t sceneSeen_ = 0, paramsSeen_ = 0, paletteSeen_ = 0;
    std::array<std::array<float, 4>, 256> palette_{};
};

}
