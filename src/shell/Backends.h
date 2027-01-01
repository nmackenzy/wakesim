#pragma once
#include <memory>
#include <string>

#include "ISolver.h"
#include "model/Model.h"

namespace wakesim {

struct CudaAvailability {
    bool built = false;
    bool usable = false;
    std::string reason;
};

// needs a current gl context
CudaAvailability detectCuda();

// throws on failure
std::unique_ptr<ISolver> createSolver(Backend b);

const char* backendName(Backend b);

}
