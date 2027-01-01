#pragma once
#include <array>

namespace wakesim {

enum class Regime : int { Creeping, Attached, Bubble, Karman, Turbulent };
inline constexpr int kRegimeCount = 5;

struct RegimePreset {
    Regime regime;
    const char* name;
    int targetRe;
    float nuSlider;
    float u;
};

inline constexpr std::array<RegimePreset, kRegimeCount> kRegimes{{
    {Regime::Creeping, "Creeping flow", 5, 0.06f, 0.00469f},
    {Regime::Attached, "Attached laminar", 15, 0.045f, 0.01055f},
    {Regime::Bubble, "Steady separation bubble", 30, 0.04f, 0.01875f},
    {Regime::Karman, "K\xC3\xA1rm\xC3\xA1n vortex street", 100, 0.02f, 0.03125f},
    {Regime::Turbulent, "Turbulent wake", 1000, 0.0048f, 0.075f},
}};

inline constexpr float kMinInflow = 0.004f, kMaxInflow = 0.10f, kDefaultInflow = 0.03125f;
inline constexpr float kMinNu = 0.003f, kMaxNu = 0.10f, kDefaultNu = 0.02f;
inline constexpr std::array<int, 5> kRowOptions{256, 384, 512, 768, 1024};
inline constexpr int kDefaultRows = 512;
inline constexpr int kMinStepsPerFrame = 1, kMaxStepsPerFrame = 64, kDefaultStepsPerFrame = 8;

}
