#pragma once
// solver interface
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

namespace wakesim {

struct GridSize {
    int nx, ny;
};

struct SimParams {
    float u;          // inflow speed
    float nu;         // viscosity
    float cSmag;      // smagorinsky
    int   kickSteps;
    float kickFrac;
};

// one per cell
struct OutputCell {
    float ux, uy, dye, id;
};
inline constexpr std::size_t kOutputCellBytes = sizeof(OutputCell);
static_assert(kOutputCellBytes == 16);

inline constexpr float kSmagorinsky = 0.1f;
inline constexpr int   kKickSteps   = 500;
inline constexpr float kKickFrac    = 0.02f;
inline constexpr std::uint8_t kTempObstacleId = 255;

class ISolver {
public:
    virtual ~ISolver() = default;
    virtual const char* name() const = 0;
    // allocates, sets initial state
    virtual void reset(GridSize, std::uint32_t glOutputBuffer) = 0;
    virtual void setMask(std::span<const std::uint8_t> ids) = 0;  // row-major, y up
    virtual void setParams(const SimParams&) = 0;
    virtual void step(int n) = 0;
    virtual void publish() = 0;
};

std::unique_ptr<ISolver> makeGlSolver();
std::unique_ptr<ISolver> makeCudaSolver();
bool cudaUsable(std::string& reasonIfNot);

}
