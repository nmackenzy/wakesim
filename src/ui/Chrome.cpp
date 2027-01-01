#include "Chrome.h"

#include <imgui.h>

#include <cstdio>
#include <string>

#include "Panel.h"
#include "Style.h"
#include "Widgets.h"

namespace wakesim::ui {
namespace {

constexpr ImGuiWindowFlags kPillFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
                                        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

// imgui grows windows to fit the radius
void pushPill(float radius) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, radius);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(14), S(8)));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
}
void popPill() { ImGui::PopStyleVar(3); }

const char* modeName(ViewMode v) {
    return v == ViewMode::Vorticity ? "Vorticity" : v == ViewMode::Speed ? "Speed" : "Dye";
}

void statusPill(const Model& m) {
    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(disp.x - S(12), disp.y - S(12)), ImGuiCond_Always, ImVec2(1, 1));
    pushPill(S(14));
    if (ImGui::Begin("##status", nullptr, kPillFlags)) {
        ReReadout re = m.reynolds();
        std::string line1 = std::string(modeName(m.mode())) + " \xC2\xB7 Re " + re.text;
        ImGui::TextUnformatted(line1.c_str());
        char line2[96];
        const char* be = m.backend().active == Backend::Cuda ? "CUDA" : "OpenGL";
        if (m.running())
            std::snprintf(line2, sizeof line2, "%.0f fps \xC2\xB7 %.0f MLUPS \xC2\xB7 %s", double(m.stats().fps),
                          double(m.stats().mlups), be);
        else
            std::snprintf(line2, sizeof line2, "Paused \xC2\xB7 %.0f MLUPS \xC2\xB7 %s", double(m.stats().mlups), be);
        ImGui::PushStyleColor(ImGuiCol_Text, col::kTextSecondary);
        ImGui::TextUnformatted(line2);
        ImGui::PopStyleColor();
    }
    ImGui::End();
    popPill();
}

// corner brackets, out = expand, in = contract
void fullscreenIcon(ImDrawList* dl, ImVec2 c, float r, bool contract, ImU32 col) {
    const float k = r * 0.45f, t = S(1.5f);
    for (int sx = -1; sx <= 1; sx += 2)
        for (int sy = -1; sy <= 1; sy += 2) {
            ImVec2 corner(c.x + float(sx) * r, c.y + float(sy) * r);
            if (contract) {
                ImVec2 in(c.x + float(sx) * (r - k), c.y + float(sy) * (r - k));
                dl->AddLine(ImVec2(in.x, corner.y), in, col, t);
                dl->AddLine(ImVec2(corner.x, in.y), in, col, t);
            } else {
                dl->AddLine(corner, ImVec2(corner.x - float(sx) * k, corner.y), col, t);
                dl->AddLine(corner, ImVec2(corner.x, corner.y - float(sy) * k), col, t);
            }
        }
}

void fullscreenButton(Model& m) {
    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(disp.x - S(12), S(12)), ImGuiCond_Always, ImVec2(1, 0));
    pushPill(S(18));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(6), S(6)));
    if (ImGui::Begin("##fullscreen", nullptr, kPillFlags)) {
        const float sz = S(24);
        if (ImGui::InvisibleButton("##fs", ImVec2(sz, sz))) m.requestFullscreenToggle();
        ImVec2 a = ImGui::GetItemRectMin();
        ImU32 c = ImGui::IsItemHovered() ? col::kText : col::kTextSecondary;
        fullscreenIcon(ImGui::GetWindowDrawList(), ImVec2(a.x + sz * 0.5f, a.y + sz * 0.5f), sz * 0.32f,
                       m.fullscreen(), c);
        ImGui::SetItemTooltip(m.fullscreen() ? "Exit fullscreen (F11)" : "Fullscreen (F11)");
    }
    ImGui::End();
    ImGui::PopStyleVar();
    popPill();
}

void toggleBar(Model& m) {
    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    const float w = S(16), h = S(56);
    const float x = panelLeft() + S(320);
    ImGui::SetNextWindowPos(ImVec2(x, disp.y * 0.5f - h * 0.5f));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(6));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(1, 1));
    if (ImGui::Begin("##toggle", nullptr, kPillFlags & ~ImGuiWindowFlags_AlwaysAutoResize)) {
        if (ImGui::InvisibleButton("##tg", ImVec2(w, h))) m.togglePanel();
        ImVec2 a = ImGui::GetItemRectMin();
        ImU32 c = ImGui::IsItemHovered() ? col::kText : col::kTextSecondary;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float cx = a.x + w * 0.5f, cy = a.y + h * 0.5f, k = S(3.5f);
        float dir = m.panelCollapsed() ? 1.0f : -1.0f;
        dl->AddLine(ImVec2(cx - dir * k * 0.5f, cy - k), ImVec2(cx + dir * k * 0.5f, cy), c, S(1.5f));
        dl->AddLine(ImVec2(cx + dir * k * 0.5f, cy), ImVec2(cx - dir * k * 0.5f, cy + k), c, S(1.5f));
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
}

}

void drawChrome(Model& m) {
    toggleBar(m);
    statusPill(m);
    fullscreenButton(m);
}

}
