// clang-format off
#include <glad/gl.h>  // before interop, avoids gl/gl.h
// clang-format on
#include <cuda_gl_interop.h>
#include <cuda_runtime.h>

#include <stdexcept>
#include <string>

#include "CudaSolver.h"
#include "kernels.cuh"

namespace wakesim {
namespace {

// wide rows, contiguous memory
constexpr int kBx = 64, kBy = 4;
int g_device = 0;  // device driving gl

void check(cudaError_t e, const char* what) {
    if (e != cudaSuccess) throw std::runtime_error(std::string("CUDA ") + what + " failed: " + cudaGetErrorString(e));
}

dim3 blocks2d(GridSize g) { return dim3(unsigned((g.nx + kBx - 1) / kBx), unsigned((g.ny + kBy - 1) / kBy)); }
const dim3 kBlock(kBx, kBy);

cuda::KernelParams kernelParams(GridSize g, const SimParams& p, float kick) {
    return {g.nx, g.ny, p.u, kick, 3.0f * p.nu + 0.5f, 18.0f * 1.41421356f * p.cSmag * p.cSmag};
}

}

CudaSolver::CudaSolver() {
    std::string why;
    if (!cudaUsable(why)) throw std::runtime_error(why);
    check(cudaSetDevice(g_device), "cudaSetDevice");
}

CudaSolver::~CudaSolver() {
    release();
}

void CudaSolver::release() {
    // before the gl buffer is freed
    if (resource_) cudaGraphicsUnregisterResource(static_cast<cudaGraphicsResource_t>(resource_));
    resource_ = nullptr;
    void* bufs[] = {f_[0], f_[1], dye_[0], dye_[1], vel_, mask_, maskPrev_};
    for (void* b : bufs)
        if (b) cudaFree(b);
    f_[0] = f_[1] = dye_[0] = dye_[1] = vel_ = nullptr;
    mask_ = maskPrev_ = nullptr;
}

void CudaSolver::reset(GridSize g, std::uint32_t glOutputBuffer) {
    release();
    grid_ = g;
    const size_t n = size_t(g.nx) * size_t(g.ny);
    for (int k = 0; k < 2; ++k) {
        check(cudaMalloc(reinterpret_cast<void**>(&f_[k]), 9 * n * sizeof(float)), "cudaMalloc");
        check(cudaMalloc(reinterpret_cast<void**>(&dye_[k]), n * sizeof(float)), "cudaMalloc");
    }
    check(cudaMalloc(reinterpret_cast<void**>(&vel_), n * 2 * sizeof(float)), "cudaMalloc");
    check(cudaMalloc(reinterpret_cast<void**>(&mask_), n), "cudaMalloc");
    check(cudaMalloc(reinterpret_cast<void**>(&maskPrev_), n), "cudaMalloc");
    check(cudaMemset(mask_, 0, n), "cudaMemset");
    check(cudaMemset(maskPrev_, 0, n), "cudaMemset");
    cudaGraphicsResource_t res = nullptr;
    check(cudaGraphicsGLRegisterBuffer(&res, glOutputBuffer, cudaGraphicsRegisterFlagsWriteDiscard),
          "cudaGraphicsGLRegisterBuffer");  // once per reset
    resource_ = res;
    cur_ = 0;
    stepCount_ = 0;
    pendingInit_ = true;
}

void CudaSolver::setParams(const SimParams& p) { params_ = p; }

void CudaSolver::applyMask(bool init) {
    cuda::applyMask<<<blocks2d(grid_), kBlock>>>(kernelParams(grid_, params_, 0.0f), init ? 1 : 0, f_[cur_], dye_[cur_],
                                                 reinterpret_cast<float2*>(vel_), mask_, maskPrev_);
    check(cudaGetLastError(), "apply_mask");
}

void CudaSolver::setMask(std::span<const std::uint8_t> ids) {
    if (!mask_ || ids.size() != size_t(grid_.nx) * size_t(grid_.ny)) return;
    check(cudaMemcpy(mask_, ids.data(), ids.size(), cudaMemcpyHostToDevice), "mask upload");
    if (!pendingInit_) applyMask(false);
}

void CudaSolver::step(int n) {
    if (!mask_) return;
    if (pendingInit_) {
        applyMask(true);
        pendingInit_ = false;
    }
    const dim3 blocks = blocks2d(grid_);
    float2* vel = reinterpret_cast<float2*>(vel_);
    for (int s = 0; s < n; ++s) {
        float kick = stepCount_ < params_.kickSteps ? params_.kickFrac * params_.u : 0.0f;
        cuda::KernelParams k = kernelParams(grid_, params_, kick);
        // store velocity on the last step only
        if (s == n - 1) cuda::step<true><<<blocks, kBlock>>>(k, f_[cur_], f_[1 - cur_], dye_[cur_], dye_[1 - cur_], vel, mask_);
        else cuda::step<false><<<blocks, kBlock>>>(k, f_[cur_], f_[1 - cur_], dye_[cur_], dye_[1 - cur_], vel, mask_);
        cur_ = 1 - cur_;
        ++stepCount_;
    }
    check(cudaGetLastError(), "step");
}

void CudaSolver::publish() {
    if (!mask_ || !resource_) return;
    if (pendingInit_) {
        applyMask(true);
        pendingInit_ = false;
    }
    // syncs with opengl
    cudaGraphicsResource_t res = static_cast<cudaGraphicsResource_t>(resource_);
    check(cudaGraphicsMapResources(1, &res), "cudaGraphicsMapResources");
    void* ptr = nullptr;
    size_t size = 0;
    cudaError_t e = cudaGraphicsResourceGetMappedPointer(&ptr, &size, res);
    if (e == cudaSuccess) {
        cuda::publish<<<blocks2d(grid_), kBlock>>>(kernelParams(grid_, params_, 0.0f), static_cast<float4*>(ptr),
                                                   reinterpret_cast<float2*>(vel_), dye_[cur_], mask_);
        e = cudaGetLastError();
    }
    check(cudaGraphicsUnmapResources(1, &res), "cudaGraphicsUnmapResources");
    check(e, "publish");
}

namespace {
__global__ void probeKernel(int* p) { *p = 1; }
}

bool cudaUsable(std::string& reasonIfNot) {
    int count = 0;
    cudaError_t e = cudaGetDeviceCount(&count);
    if (e == cudaErrorInsufficientDriver) {
        reasonIfNot = "The NVIDIA driver is too old for CUDA 13 (R580 or newer is needed).";
        return false;
    }
    if (e != cudaSuccess || count == 0) {
        reasonIfNot = "No NVIDIA GPU with a CUDA driver was found.";
        return false;
    }
    // gl must run on a cuda device
    unsigned glCount = 0;
    int glDevices[8] = {};
    e = cudaGLGetDevices(&glCount, glDevices, 8, cudaGLDeviceListAll);
    if (e != cudaSuccess || glCount == 0) {
        cudaGetLastError();
        reasonIfNot = "OpenGL is not running on the NVIDIA GPU (for example, integrated graphics drives the display).";
        return false;
    }
    cudaDeviceProp prop{};
    if (cudaGetDeviceProperties(&prop, glDevices[0]) != cudaSuccess || prop.major * 10 + prop.minor < 75) {
        reasonIfNot = "CUDA needs an NVIDIA GPU with compute capability 7.5 or newer.";
        return false;
    }
    g_device = glDevices[0];
    // binary has code for this device
    cudaFuncAttributes attr{};
    if (cudaSetDevice(g_device) != cudaSuccess || cudaFuncGetAttributes(&attr, probeKernel) != cudaSuccess) {
        cudaGetLastError();
        reasonIfNot = "This build has no CUDA code for this GPU.";
        return false;
    }
    return true;
}

std::unique_ptr<ISolver> makeCudaSolver() { return std::make_unique<CudaSolver>(); }

}
