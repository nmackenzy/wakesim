#include "geometry/Rasterize.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace wakesim {

void Rasterizer::rasterize(int nx, int ny, std::span<const RasterShape> shapes, std::vector<std::uint8_t>& mask) {
    mask.resize(size_t(nx) * size_t(ny));
    std::memset(mask.data(), 0, mask.size());
    const float k = float(ny);  // world to cells

    for (const RasterShape& s : shapes) {
        const size_t n = s.world.size();
        if (n < 3) continue;
        float ylo = s.world[0].y, yhi = ylo;
        for (Vec2 p : s.world) {
            ylo = std::min(ylo, p.y);
            yhi = std::max(yhi, p.y);
        }
        // rows covered by bounds
        int j0 = std::max(1, int(std::ceil(ylo * k - 0.5f)));
        int j1 = std::min(ny - 2, int(std::floor(yhi * k - 0.5f)));
        for (int j = j0; j <= j1; ++j) {
            const float yc = (float(j) + 0.5f) / k;
            xs_.clear();
            for (size_t i = 0; i < n; ++i) {
                Vec2 a = s.world[i], b = s.world[(i + 1) % n];
                // half-open, shared vertices count once
                if ((a.y <= yc && b.y > yc) || (b.y <= yc && a.y > yc)) {
                    float t = (yc - a.y) / (b.y - a.y);
                    xs_.push_back(a.x + t * (b.x - a.x));
                }
            }
            std::sort(xs_.begin(), xs_.end());
            std::uint8_t* row = mask.data() + size_t(j) * size_t(nx);
            for (size_t q = 0; q + 1 < xs_.size(); q += 2) {
                // centres in [x0, x1)
                int i0 = std::max(1, int(std::ceil(xs_[q] * k - 0.5f)));
                int i1 = std::min(nx - 2, int(std::ceil(xs_[q + 1] * k - 0.5f)) - 1);
                for (int i = i0; i <= i1; ++i) row[i] = s.id;
            }
        }
    }
}

}
