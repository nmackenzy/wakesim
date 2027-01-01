#pragma once
#include <array>
#include <cstdint>

#include "geometry/Outline.h"
#include "math/Transform2.h"

namespace wakesim {

enum class BodyKind : std::uint8_t { Circle, Square, Airfoil, Shape };

using Color = std::array<float, 3>;  // srgb, 0..1

constexpr Color hexColor(std::uint32_t v) {
    return {float((v >> 16) & 255) / 255.0f, float((v >> 8) & 255) / 255.0f, float(v & 255) / 255.0f};
}

inline constexpr Color kDefaultBodyColor = hexColor(0xc7cbd3);
inline constexpr float kMinBodyScale = 0.3f;
inline constexpr float kMaxBodyScale = 3.0f;
inline constexpr int kMaxBodies = 254;

struct Body {
    BodyKind kind = BodyKind::Circle;
    std::uint64_t seq = 0;  // creation order
    Outline outline;        // local, centroid at origin, ccw
    Vec2 center{};          // world
    float scale = 1.0f;
    float angle = 0.0f;     // radians, -pi..pi, ccw
    Color color = kDefaultBodyColor;

    Transform2 transform() const { return {center, scale, angle}; }
};

}
