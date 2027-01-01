#include "Widgets.h"

#include <imgui_internal.h>

#include <cmath>
#include <vector>

namespace wakesim::ui {
namespace {
std::vector<ImGuiID> g_exempt;
}

void sectionHeader(const char* upper) {
    ImGui::Dummy(ImVec2(0, S(6)));
    ImGui::PushFont(fonts().semibold, kHeaderFontPx);
    ImGui::PushStyleColor(ImGuiCol_Text, col::kTextSecondary);
    ImGui::TextUnformatted(upper);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}

void fieldLabel(const char* text, const char* valueRight) {
    const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
    ImGui::PushStyleColor(ImGuiCol_Text, col::kTextSecondary);
    ImGui::TextUnformatted(text);
    if (valueRight) {
        float w = ImGui::CalcTextSize(valueRight).x;
        ImGui::SameLine(right - w);
        ImGui::TextUnformatted(valueRight);
    }
    ImGui::PopStyleColor();
}

bool toggleButton(const char* label, bool on, ImVec2 size) {
    if (on) {
        ImGui::PushStyleColor(ImGuiCol_Button, col::kSelected);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, col::kSelected);
    }
    bool pressed = ImGui::Button(label, size);
    if (on) ImGui::PopStyleColor(2);
    return pressed;
}

bool colorPicker(const char* label, Color& c) {
    return ImGui::ColorEdit3(label, c.data(),
                             ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoAlpha |
                                 ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_PickerHueBar);
}

void dashedPolyline(ImDrawList* dl, std::span<const ImVec2> pts, bool closed, ImU32 col, float thickness, float dash,
                    float gap) {
    const size_t n = pts.size();
    if (n < 2) return;
    const size_t segs = closed ? n : n - 1;
    const float period = dash + gap;
    float phase = 0.0f;  // position in the dash period
    for (size_t i = 0; i < segs; ++i) {
        ImVec2 a = pts[i], b = pts[(i + 1) % n];
        float dx = b.x - a.x, dy = b.y - a.y;
        float len = std::sqrt(dx * dx + dy * dy);
        float t = 0.0f;
        while (t < len) {
            float inPeriod = std::fmod(phase, period);
            bool on = inPeriod < dash;
            float remain = on ? dash - inPeriod : period - inPeriod;
            float step = std::fmin(remain, len - t);
            if (on) {
                ImVec2 p0(a.x + dx * (t / len), a.y + dy * (t / len));
                ImVec2 p1(a.x + dx * ((t + step) / len), a.y + dy * ((t + step) / len));
                dl->AddLine(p0, p1, col, thickness);
            }
            t += step;
            phase += step;
        }
    }
}

void dashedRect(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 col, float thickness, float dash, float gap) {
    ImVec2 pts[4] = {a, ImVec2(b.x, a.y), b, ImVec2(a.x, b.y)};
    dashedPolyline(dl, pts, true, col, thickness, dash, gap);
}

void beginFrameExempt() { g_exempt.clear(); }

void markDrawExempt() { g_exempt.push_back(ImGui::GetItemID()); }

bool nonExemptControlActivated() {
    ImGuiContext& g = *GImGui;
    if (g.ActiveId == 0 || !g.ActiveIdIsJustActivated) return false;
    for (ImGuiID id : g_exempt)
        if (id == g.ActiveId) return false;
    if (ImGuiWindow* w = g.ActiveIdWindow) {
        // background and scrollbars do not count
        if (g.ActiveId == w->MoveId) return false;
        if (g.ActiveId == ImGui::GetWindowScrollbarID(w, ImGuiAxis_Y) ||
            g.ActiveId == ImGui::GetWindowScrollbarID(w, ImGuiAxis_X))
            return false;
    }
    return true;
}

}
