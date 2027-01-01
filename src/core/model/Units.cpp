#include "model/Units.h"

#include <algorithm>
#include <cmath>

namespace wakesim {

Grid gridForViewport(float vpW, float vpH, int ny) {
    float a = vpH > 0.0f ? vpW / vpH : 1.0f;
    a = std::clamp(a, kMinAspect, kMaxAspect);
    int nx = int(std::lround(float(ny) * a));
    return {std::min(nx, kMaxNx), ny};
}

PixelRect fieldRect(float domainAspect, float vpW, float vpH) {
    float h = vpH;
    float w = h * domainAspect;
    if (w > vpW) {
        w = vpW;
        h = w / domainAspect;
    }
    return {std::floor((vpW - w) * 0.5f), std::floor((vpH - h) * 0.5f), w, h};
}

float nuSolver(float nuSlider, int ny) {
    return std::max(nuSlider * float(ny) / float(kReferenceRows), kNuFloor);
}

float reynolds(float u, float lWorld, int ny, float nuSolverValue) {
    return u * (lWorld * float(ny)) / nuSolverValue;
}

}
