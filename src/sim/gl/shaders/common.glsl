#version 450 core
// prepended to every kernel

layout(local_size_x = 16, local_size_y = 16) in;

// d2q9
const int CX[9] = int[9](0, 1, 0, -1, 0, 1, -1, -1, 1);
const int CY[9] = int[9](0, 0, 1, 0, -1, 1, 1, -1, -1);
const float W[9] = float[9](4.0 / 9.0, 1.0 / 9.0, 1.0 / 9.0, 1.0 / 9.0, 1.0 / 9.0,
                            1.0 / 36.0, 1.0 / 36.0, 1.0 / 36.0, 1.0 / 36.0);
const int OPP[9] = int[9](0, 3, 4, 1, 2, 7, 8, 5, 6);

layout(std430, binding = 0) buffer FSrc { float fSrc[]; };
layout(std430, binding = 1) buffer FDst { float fDst[]; };
layout(std430, binding = 2) buffer Vel { vec2 vel[]; };
layout(std430, binding = 3) buffer DyeSrc { float dyeSrc[]; };
layout(std430, binding = 4) buffer DyeDst { float dyeDst[]; };
layout(std430, binding = 5) buffer Mask { uint mask[]; };
layout(std430, binding = 6) buffer MaskPrev { uint maskPrev[]; };
layout(std430, binding = 7) buffer Out { vec4 outCells[]; };

layout(location = 0) uniform ivec2 uGrid;
layout(location = 1) uniform float uU;      // inflow speed
layout(location = 2) uniform float uKick;   // kick velocity
layout(location = 3) uniform float uTau0;   // 3 nu + 1/2
layout(location = 4) uniform float uCs;     // smagorinsky
layout(location = 5) uniform int   uInit;   // 1 = full init

// one fma step rounds division and sqrt like ieee
float divp(float a, float b) {
    precise float y = 1.0 / b;
    precise float q = a * y;
    precise float r = fma(-q, b, a);
    precise float res = fma(r, y, q);
    return res;
}
float sqrtp(float x) {
    if (!(x > 0.0)) return sqrt(x);
    precise float s = sqrt(x);
    precise float r = fma(-s, s, x);
    precise float res = fma(r, 0.5 / s, s);
    return res;
}

// equilibrium
float feq(int i, float rho, vec2 u) {
    precise float cu = float(CX[i]) * u.x + float(CY[i]) * u.y;
    precise float uu = u.x * u.x + u.y * u.y;
    precise float r = W[i] * rho * (1.0 + 3.0 * cu + 4.5 * cu * cu - 1.5 * uu);
    return r;
}
