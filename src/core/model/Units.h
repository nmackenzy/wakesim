#pragma once
#include "math/Vec2.h"

namespace wakesim {

struct Grid {
    int nx = 0;
    int ny = 0;
    constexpr bool operator==(const Grid&) const = default;
    // width in world units
    float aspect() const { return ny > 0 ? float(nx) / float(ny) : 1.0f; }
};

inline constexpr int   kMaxNx          = 2048;
inline constexpr int   kReferenceRows  = 512;
inline constexpr float kNuFloor        = 0.0025f;
inline constexpr float kMinAspect      = 1.0f;
inline constexpr float kMaxAspect      = 4.0f;

Grid gridForViewport(float vpW, float vpH, int ny);

// top-left origin
struct PixelRect {
    float x = 0, y = 0, w = 0, h = 0;
    constexpr bool operator==(const PixelRect&) const = default;
};

// fits the domain, letterboxed
PixelRect fieldRect(float domainAspect, float vpW, float vpH);

// world to screen, y flipped
struct ViewMap {
    PixelRect rect;
    float pxPerWorld = 1.0f;

    static ViewMap make(PixelRect r) { return {r, r.h}; }
    Vec2 toScreen(Vec2 w) const { return {rect.x + w.x * pxPerWorld, rect.y + rect.h - w.y * pxPerWorld}; }
    Vec2 toWorld(Vec2 s) const { return {(s.x - rect.x) / pxPerWorld, (rect.y + rect.h - s.y) / pxPerWorld}; }
    // world units per pixel
    float worldPerPixel() const { return 1.0f / pxPerWorld; }
};

float nuSolver(float nuSlider, int ny);
float reynolds(float u, float lWorld, int ny, float nuSolverValue);

}
