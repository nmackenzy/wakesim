#pragma once
#include <cstdint>

struct ImFont;

namespace wakesim::ui {

inline constexpr float kBodyFontPx = 14.0f;
inline constexpr float kHeaderFontPx = 11.0f;

struct Fonts {
    ImFont* regular = nullptr;
    ImFont* semibold = nullptr;
};

// embedded, not owned by the atlas
void loadFonts();
const Fonts& fonts();

// call on scale change
void applyStyle(float contentScale);
float scale();

// packed abgr
namespace col {
inline constexpr std::uint32_t rgba(int r, int g, int b, float a) {
    return (std::uint32_t(a * 255.0f + 0.5f) << 24) | (std::uint32_t(b) << 16) | (std::uint32_t(g) << 8) | std::uint32_t(r);
}
inline constexpr std::uint32_t kText = rgba(0xe6, 0xe7, 0xea, 1.0f);
inline constexpr std::uint32_t kTextSecondary = rgba(0x9a, 0x9c, 0xa3, 1.0f);
inline constexpr std::uint32_t kPanelBg = rgba(0x12, 0x13, 0x16, 0.62f);
inline constexpr std::uint32_t kBorder = rgba(255, 255, 255, 0.08f);
inline constexpr std::uint32_t kWidget = rgba(255, 255, 255, 0.06f);
inline constexpr std::uint32_t kWidgetHover = rgba(255, 255, 255, 0.10f);
inline constexpr std::uint32_t kWidgetActive = rgba(255, 255, 255, 0.16f);
inline constexpr std::uint32_t kSelected = rgba(255, 255, 255, 0.22f);
}

}
