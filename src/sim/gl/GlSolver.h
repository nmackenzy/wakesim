#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "ISolver.h"

namespace wakesim {

class GlSolver final : public ISolver {
public:
    GlSolver();  // throws on failure
    ~GlSolver() override;

    const char* name() const override { return "OpenGL"; }
    void reset(GridSize g, std::uint32_t glOutputBuffer) override;
    void setMask(std::span<const std::uint8_t> ids) override;
    void setParams(const SimParams& p) override;
    void step(int n) override;
    void publish() override;

private:
    enum Prog { ApplyMask, CollideStream, Outflow, Dye, Publish, ProgCount };
    struct Program {
        std::uint32_t id = 0;
        int grid = -1, u = -1, kick = -1, tau0 = -1, cs = -1, init = -1;
    };

    void release();
    void bindAll();
    void setCommon(const Program& p);
    void dispatch2d(const Program& p);
    void runApplyMask(bool init);

    std::array<Program, ProgCount> progs_{};
    GridSize grid_{0, 0};
    SimParams params_{0.0f, 0.02f, kSmagorinsky, kKickSteps, kKickFrac};
    std::uint32_t f_[2] = {0, 0};
    std::uint32_t dye_[2] = {0, 0};
    std::uint32_t vel_ = 0, mask_ = 0, maskPrev_ = 0, out_ = 0;
    int cur_ = 0;               // source index
    long long stepCount_ = 0;   // since reset
    bool pendingInit_ = false;  // waits for first params
    std::vector<std::uint32_t> wide_;  // reused
};

}
