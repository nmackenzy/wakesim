#pragma once
#include <array>
#include <cstdint>
#include <span>

namespace wakesim {

enum class FieldMode : int { Vorticity = 0, Speed = 1, Dye = 2 };

using Rgb = std::array<float, 3>;

struct FieldColors {
    Rgb clockwise, neutral, counterClockwise;  // vorticity
    Rgb slow, fast;                            // speed
    Rgb dye, fluid;                            // dye
};

struct FieldDrawParams {
    FieldMode mode = FieldMode::Vorticity;
    FieldColors colors{};
    float u = 0.03125f;     // inflow speed
    float gain = 0.25f;     // vorticity gain
    // framebuffer pixels, top-left origin
    int rectX = 0, rectY = 0, rectW = 0, rectH = 0;
    int fbW = 0, fbH = 0;
    Rgb background{};       // letterbox
};

class FieldRenderer {
public:
    FieldRenderer();  // throws on shader failure
    ~FieldRenderer();
    FieldRenderer(const FieldRenderer&) = delete;
    FieldRenderer& operator=(const FieldRenderer&) = delete;

    // old buffer lives until released
    std::uint32_t resize(int nx, int ny);
    void releaseRetired();
    std::uint32_t outputBuffer() const { return output_; }
    int nx() const { return nx_; }
    int ny() const { return ny_; }

    // indexed by body id, 255 = temporary
    void setPalette(std::span<const std::array<float, 4>, 256> palette);

    void draw(const FieldDrawParams& p);

private:
    std::uint32_t program_ = 0;
    std::uint32_t vao_ = 0;
    std::uint32_t output_ = 0;
    std::uint32_t retired_ = 0;
    std::uint32_t palette_ = 0;
    int nx_ = 0, ny_ = 0;
};

}
