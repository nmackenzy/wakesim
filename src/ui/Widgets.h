#pragma once
#include <imgui.h>

#include <span>
#include <string>

#include "Style.h"
#include "model/Body.h"

namespace wakesim::ui {

// scale to current dpi
inline float S(float px) { return px * scale(); }

void sectionHeader(const char* upper);
void fieldLabel(const char* text, const char* valueRight = nullptr);
// highlighted when on
bool toggleButton(const char* label, bool on, ImVec2 size);
// true when changed
bool colorPicker(const char* label, Color& c);

// dashes by arc length
void dashedPolyline(ImDrawList* dl, std::span<const ImVec2> pts, bool closed, ImU32 col, float thickness, float dash,
                    float gap);
void dashedRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float thickness, float dash, float gap);

// exempt from cancelling a drawing
void markDrawExempt();
void beginFrameExempt();
// cancels if another control was used
bool nonExemptControlActivated();

}
