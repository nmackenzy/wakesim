#pragma once
#include <cstdint>

#include "ISolver.h"

namespace wakesim {

class CudaSolver final : public ISolver {
public:
    CudaSolver();  // throws on failure
    ~CudaSolver() override;

    const char* name() const override { return "CUDA"; }
    void reset(GridSize g, std::uint32_t glOutputBuffer) override;
    void setMask(std::span<const std::uint8_t> ids) override;
    void setParams(const SimParams& p) override;
    void step(int n) override;
    void publish() override;

private:
    void release();
    void applyMask(bool init);

    GridSize grid_{0, 0};
    SimParams params_{0.0f, 0.02f, kSmagorinsky, kKickSteps, kKickFrac};
    float* f_[2] = {nullptr, nullptr};
    float* dye_[2] = {nullptr, nullptr};
    float* vel_ = nullptr;  // float2 per cell
    std::uint8_t* mask_ = nullptr;  // body ids
    std::uint8_t* maskPrev_ = nullptr;
    void* resource_ = nullptr;  // cuda graphics resource
    int cur_ = 0;
    long long stepCount_ = 0;
    bool pendingInit_ = false;
};

}
