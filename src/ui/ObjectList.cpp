#include "ObjectList.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string>

#include "Style.h"
#include "Widgets.h"
#include "model/Naming.h"

namespace wakesim::ui {
namespace {

int g_lastSelected = -1;
size_t g_lastCount = 0;
bool g_lastGhost = false;

constexpr float kRadToDeg = 180.0f / std::numbers::pi_v<float>;

float entryHeight(int rows) {
    const ImGuiStyle& st = ImGui::GetStyle();
    return 2.0f * S(8) + float(rows) * ImGui::GetFrameHeight() + float(rows - 1) * st.ItemSpacing.y;
}

// right-aligned x
bool closeButton(const char* id, float right) {
    const float h = ImGui::GetFrameHeight();
    ImGui::SameLine();
    ImGui::SetCursorScreenPos(ImVec2(right - h, ImGui::GetCursorScreenPos().y));
    ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0, 0, 0, 0));
    bool p = ImGui::Button(id, ImVec2(h, h));
    ImGui::PopStyleColor();
    return p;
}

void labelledSlider(const char* label, float labelW, float right) {
    ImGui::AlignTextToFramePadding();
    ImGui::PushStyleColor(ImGuiCol_Text, col::kTextSecondary);
    ImGui::TextUnformatted(label);
    ImGui::PopStyleColor();
    ImGui::SameLine(labelW);
    ImGui::SetNextItemWidth(right - ImGui::GetCursorScreenPos().x);
}

// ghost = in-progress drawing
void entry(Model& m, int i, bool ghost, bool scrollTo) {
    const bool circle = !ghost && m.bodies()[size_t(i)].kind == BodyKind::Circle;
    const int rows = circle ? 2 : 3;
    const float h = entryHeight(rows);
    const float w = ImGui::GetContentRegionAvail().x;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 p1(p0.x + w, p0.y + h);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const bool selected = !ghost && m.selected() == i;

    ImGui::PushID(ghost ? -1 : i);
    // background click selects
    ImGui::SetNextItemAllowOverlap();
    if (ImGui::InvisibleButton("##bg", ImVec2(w, h)) && !ghost) m.select(i);
    if (ghost) {
        dashedRect(dl, p0, p1, IM_COL32(255, 255, 255, 102), 1.0f, S(5), S(4));
    } else {
        dl->AddRectFilled(p0, p1, selected ? col::kSelected : col::kWidget, S(6));
    }
    if (scrollTo) ImGui::ScrollToRectEx(ImGui::GetCurrentWindow(), ImRect(p0, p1), ImGuiScrollFlags_KeepVisibleEdgeY);

    ImGui::SetCursorScreenPos(ImVec2(p0.x + S(8), p0.y + S(8)));
    ImGui::BeginGroup();
    ImGui::PushItemWidth(w - S(16));
    ImGui::PushClipRect(p0, ImVec2(p1.x - S(8), p1.y), true);
    const float labelW = S(72);
    if (ghost) {
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.4f);
        ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, 1.0f);
        ImGui::BeginDisabled();
        Color c = kDefaultBodyColor;
        ImGui::ColorEdit3("##col", c.data(), ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel);
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(m.ghostName().c_str());
        ImGui::EndDisabled();
        if (closeButton("\xC3\x97", p1.x - S(8))) m.cancelDrawing();
        ImGui::BeginDisabled();
        float s = 1.0f, a = 0.0f;
        labelledSlider("Size", labelW, p1.x - S(8));
        ImGui::SliderFloat("##size", &s, kMinBodyScale, kMaxBodyScale, "%.2f\xC3\x97");
        labelledSlider("Rotation", labelW, p1.x - S(8));
        ImGui::SliderFloat("##rot", &a, -180.0f, 180.0f, "%.0f\xC2\xB0");
        ImGui::EndDisabled();
        ImGui::PopStyleVar(2);
    } else {
        const Body& b = m.bodies()[size_t(i)];
        Color c = b.color;
        if (ImGui::ColorEdit3("##col", c.data(),
                              ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_NoAlpha |
                                  ImGuiColorEditFlags_NoOptions | ImGuiColorEditFlags_PickerHueBar))
            m.setBodyColor(i, c);
        ImGui::SameLine();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(bodyName(m.bodies(), size_t(i)).c_str());
        if (closeButton("\xC3\x97", p1.x - S(8))) {
            m.removeBody(i);
        } else {
            float s = b.scale;
            labelledSlider("Size", labelW, p1.x - S(8));
            if (ImGui::SliderFloat("##size", &s, kMinBodyScale, kMaxBodyScale, "%.2f\xC3\x97",
                                   ImGuiSliderFlags_AlwaysClamp))
                m.setBodyScale(i, s);
            if (!circle) {
                float deg = b.angle * kRadToDeg;
                labelledSlider("Rotation", labelW, p1.x - S(8));
                // show the snapped angle
                char fmt[16] = "%.0f\xC2\xB0";
                const bool snap = ImGui::GetIO().KeyShift && ImGui::IsMouseDown(ImGuiMouseButton_Left);
                if (snap) std::snprintf(fmt, sizeof fmt, "%.0f\xC2\xB0", double(deg));
                if (ImGui::SliderFloat("##rot", &deg, -180.0f, 180.0f, fmt, ImGuiSliderFlags_AlwaysClamp)) {
                    if (ImGui::GetIO().KeyShift) deg = std::round(deg / 15.0f) * 15.0f;  // shift snaps to 15 deg
                    m.setBodyAngle(i, deg / kRadToDeg);
                }
            }
        }
    }
    ImGui::PopClipRect();
    ImGui::PopItemWidth();
    ImGui::EndGroup();
    ImGui::SetCursorScreenPos(ImVec2(p0.x, p1.y + ImGui::GetStyle().ItemSpacing.y));
    ImGui::Dummy(ImVec2(0, 0));
    ImGui::PopID();
}

}

void drawObjectList(Model& m, float maxHeight) {
    const ImGuiStyle& st = ImGui::GetStyle();
    const size_t n = m.bodies().size();
    const bool ghost = m.drawing().has_value();
    float content = 0.0f;
    for (size_t i = 0; i < n; ++i)
        content += entryHeight(m.bodies()[i].kind == BodyKind::Circle ? 2 : 3) + st.ItemSpacing.y;
    if (ghost) content += entryHeight(3) + st.ItemSpacing.y;
    const float minH = entryHeight(3) + 2.0f * st.WindowPadding.y;  // always fits one entry
    const float h = std::clamp(content + 2.0f * st.WindowPadding.y, minH, std::max(minH, maxHeight));

    // scroll to new selection
    const bool selChanged = m.selected() != g_lastSelected || n != g_lastCount;
    g_lastSelected = m.selected();
    g_lastCount = n;
    const bool ghostAppeared = ghost && !g_lastGhost;
    g_lastGhost = ghost;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
    ImGui::BeginChild("##objects", ImVec2(0, h), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoNav);
    for (int i = 0; i < int(m.bodies().size()); ++i) entry(m, i, false, selChanged && i == m.selected());
    if (ghost) entry(m, -1, true, ghostAppeared);
    if (n == 0 && !ghost) {
        ImGui::PushStyleColor(ImGuiCol_Text, col::kTextSecondary);
        ImGui::TextUnformatted("No objects");
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

}
