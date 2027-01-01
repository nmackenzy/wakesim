#pragma once
#include <cstdint>
#include <span>
#include <vector>

#include "math/Vec2.h"

namespace wakesim {

struct RasterShape {
    std::span<const Vec2> world;  // world units
    std::uint8_t id;              // list index + 1, 255 = temporary
};

// buffers reused between calls
class Rasterizer {
public:
    // row-major, y up, later shapes on top, border stays 0
    void rasterize(int nx, int ny, std::span<const RasterShape> shapes, std::vector<std::uint8_t>& mask);

private:
    std::vector<float> xs_;
};

}
