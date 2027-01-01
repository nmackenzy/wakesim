#include "Backends.h"

#include <stdexcept>

#include "GlSolver.h"
#ifdef WAKESIM_HAVE_CUDA
#include "CudaSolver.h"
#endif

namespace wakesim {

const char* backendName(Backend b) { return b == Backend::Cuda ? "CUDA" : "OpenGL"; }

CudaAvailability detectCuda() {
    CudaAvailability a;
#ifdef WAKESIM_HAVE_CUDA
    a.built = true;
    a.usable = cudaUsable(a.reason);
#endif
    return a;
}

std::unique_ptr<ISolver> createSolver(Backend b) {
    if (b == Backend::Cuda) {
#ifdef WAKESIM_HAVE_CUDA
        return makeCudaSolver();
#else
        throw std::runtime_error("This build has no CUDA backend.");
#endif
    }
    return makeGlSolver();
}

}
