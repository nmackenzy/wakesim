#pragma once
// one fused kernel per step
#include <cstdint>

namespace wakesim::cuda {

struct KernelParams {
    int nx, ny;
    float u;     // inflow speed
    float kick;  // kick velocity
    float tau0;  // 3 nu + 1/2
    float smag;  // 18 sqrt(2) cs^2
};

// compile-time lattice
__device__ __forceinline__ constexpr int cx(int i) {
    constexpr int c[9] = {0, 1, 0, -1, 0, 1, -1, -1, 1};
    return c[i];
}
__device__ __forceinline__ constexpr int cy(int i) {
    constexpr int c[9] = {0, 0, 1, 0, -1, 1, 1, -1, -1};
    return c[i];
}
__device__ __forceinline__ constexpr int opp(int i) {
    constexpr int c[9] = {0, 3, 4, 1, 2, 7, 8, 5, 6};
    return c[i];
}
__device__ __forceinline__ constexpr float wt(int i) {
    return i == 0 ? 4.0f / 9.0f : (i < 5 ? 1.0f / 9.0f : 1.0f / 36.0f);
}

__device__ __forceinline__ float feq(int i, float rho, float ux, float uy, float uu) {
    float cu = float(cx(i)) * ux + float(cy(i)) * uy;
    return wt(i) * rho * (1.0f + 3.0f * cu + 4.5f * cu * cu - 1.5f * uu);
}

__device__ __forceinline__ void equilibrium(float* f, float rho, float ux, float uy) {
    float uu = ux * ux + uy * uy;
#pragma unroll
    for (int i = 0; i < 9; ++i) f[i] = feq(i, rho, ux, uy, uu);
}

// collide one interior cell
__device__ __forceinline__ void collide(const KernelParams& k, const float* __restrict__ fSrc,
                                        const std::uint8_t* __restrict__ mask, int x, int y, float* f, float& ux,
                                        float& uy) {
    const int nx = k.nx, ny = k.ny, n = nx * ny, cell = y * nx + x;
    if (mask[cell] != 0) { ux = uy = 0.0f; equilibrium(f, 1.0f, 0.0f, 0.0f); return; }
    if (x == 0 || y == 0 || y == ny - 1) { ux = k.u; uy = k.kick; equilibrium(f, 1.0f, ux, uy); return; }

    // pull with bounce-back
#pragma unroll
    for (int i = 0; i < 9; ++i) {
        int sc = cell - cy(i) * nx - cx(i);
        f[i] = (i != 0 && mask[sc] != 0) ? fSrc[opp(i) * n + cell] : fSrc[i * n + sc];
    }
    float rho = 0.0f, mx = 0.0f, my = 0.0f;
#pragma unroll
    for (int i = 0; i < 9; ++i) {
        rho += f[i];
        mx += f[i] * float(cx(i));
        my += f[i] * float(cy(i));
    }
    ux = mx / rho;
    uy = my / rho;
    if (!isfinite(rho) || !isfinite(ux) || !isfinite(uy)) {  // stability guard
        ux = uy = 0.0f;
        equilibrium(f, 1.0f, 0.0f, 0.0f);
        return;
    }
    rho = fminf(fmaxf(rho, 0.5f), 2.0f);
    float us2 = ux * ux + uy * uy;
    if (us2 > 0.09f) {
        float s = 0.3f * rsqrtf(us2);
        ux *= s;
        uy *= s;
    }
    float uu = ux * ux + uy * uy;
    float fe[9];
    float pxx = 0.0f, pxy = 0.0f, pyy = 0.0f;
#pragma unroll
    for (int i = 0; i < 9; ++i) {
        fe[i] = feq(i, rho, ux, uy, uu);
        float d = f[i] - fe[i];
        pxx += float(cx(i) * cx(i)) * d;
        pxy += float(cx(i) * cy(i)) * d;
        pyy += float(cy(i) * cy(i)) * d;
    }
    float pi = sqrtf(pxx * pxx + 2.0f * pxy * pxy + pyy * pyy);
    float tau = 0.5f * (k.tau0 + sqrtf(k.tau0 * k.tau0 + k.smag * pi / rho));
    float omega = 1.0f / tau;
#pragma unroll
    for (int i = 0; i < 9; ++i) f[i] -= omega * (f[i] - fe[i]);
}

__device__ __forceinline__ float dyeAt(const float* __restrict__ d, int x, int y, int nx, int ny) {
    x = min(max(x, 0), nx - 1);
    y = min(max(y, 0), ny - 1);
    return d[y * nx + x];
}

// semi-lagrangian dye
__device__ __forceinline__ float advectDye(const KernelParams& k, const float* __restrict__ dSrc, int x, int y,
                                           float ux, float uy) {
    if (x == 0) return ((y * 16) / k.ny) & 1 ? 1.0f : 0.0f;
    float qx = float(x) - ux, qy = float(y) - uy;
    float flx = floorf(qx), fly = floorf(qy);
    int ix = int(flx), iy = int(fly);
    float tx = qx - flx, ty = qy - fly;
    float a = dyeAt(dSrc, ix, iy, k.nx, k.ny), b = dyeAt(dSrc, ix + 1, iy, k.nx, k.ny);
    float c = dyeAt(dSrc, ix, iy + 1, k.nx, k.ny), d = dyeAt(dSrc, ix + 1, iy + 1, k.nx, k.ny);
    float bottom = a + (b - a) * tx;
    float top = c + (d - c) * tx;
    return bottom + (top - bottom) * ty;
}

// last column recomputes its neighbour: zero-gradient outflow
template <bool StoreVel>
__global__ void __launch_bounds__(256) step(KernelParams k, const float* __restrict__ fSrc, float* __restrict__ fDst,
                                            const float* __restrict__ dSrc, float* __restrict__ dDst,
                                            float2* __restrict__ vel, const std::uint8_t* __restrict__ mask) {
    const int x = blockIdx.x * blockDim.x + threadIdx.x;
    const int y = blockIdx.y * blockDim.y + threadIdx.y;
    const int nx = k.nx, ny = k.ny;
    if (x >= nx || y >= ny) return;
    const int n = nx * ny, cell = y * nx + x;
    float f[9], ux, uy;
    collide(k, fSrc, mask, x < nx - 1 ? x : nx - 2, y, f, ux, uy);
#pragma unroll
    for (int i = 0; i < 9; ++i) fDst[i * n + cell] = f[i];
    if (StoreVel) vel[cell] = make_float2(ux, uy);
    dDst[cell] = mask[cell] != 0 ? 0.0f : advectDye(k, dSrc, x, y, ux, uy);
}

// refill changed cells, or all on init
__global__ void applyMask(KernelParams k, int init, float* __restrict__ fSrc, float* __restrict__ dSrc,
                          float2* __restrict__ vel, const std::uint8_t* __restrict__ mask,
                          std::uint8_t* __restrict__ maskPrev) {
    const int x = blockIdx.x * blockDim.x + threadIdx.x;
    const int y = blockIdx.y * blockDim.y + threadIdx.y;
    if (x >= k.nx || y >= k.ny) return;
    const int n = k.nx * k.ny, cell = y * k.nx + x;
    const std::uint8_t m = mask[cell];
    if (init != 0 || m != maskPrev[cell]) {
        float ux = (init != 0 && m == 0) ? k.u : 0.0f;
        float f[9];
        equilibrium(f, 1.0f, ux, 0.0f);
#pragma unroll
        for (int i = 0; i < 9; ++i) fSrc[i * n + cell] = f[i];
        vel[cell] = make_float2(ux, 0.0f);
        dSrc[cell] = 0.0f;
    }
    maskPrev[cell] = m;
}

__global__ void publish(KernelParams k, float4* __restrict__ out, const float2* __restrict__ vel,
                        const float* __restrict__ dSrc, const std::uint8_t* __restrict__ mask) {
    const int x = blockIdx.x * blockDim.x + threadIdx.x;
    const int y = blockIdx.y * blockDim.y + threadIdx.y;
    if (x >= k.nx || y >= k.ny) return;
    const int cell = y * k.nx + x;
    float2 v = vel[cell];
    out[cell] = make_float4(v.x, v.y, dSrc[cell], float(mask[cell]));
}

}
