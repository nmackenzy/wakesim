#include "Panel.h"

#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

#include "ObjectList.h"
#include "Style.h"
#include "Widgets.h"

namespace wakesim::ui {
namespace {

constexpr float kInset = 12.0f;
constexpr float kPanelWidth = 320.0f;
constexpr float kSlideSeconds = 0.150f;

float g_progress = 0.0f;  // 0 = open, 1 = collapsed
float g_left = 0.0f;
bool g_cancelOnRelease = false;

float easeOut(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }

void animate(const Model& m) {
    float dt = ImGui::GetIO().DeltaTime;
    float target = m.panelCollapsed() ? 1.0f : 0.0f;
    float step = dt / kSlideSeconds;
    g_progress = g_progress < target ? std::min(target, g_progress + step) : std::max(target, g_progress - step);
    // ease-out
    float shown = m.panelCollapsed() ? easeOut(g_progress) : 1.0f - easeOut(1.0f - g_progress);
    g_left = S(kInset) - shown * (S(kPanelWidth) + S(kInset));
}

const char* modeName(ViewMode v) {
    switch (v) {
    case ViewMode::Vorticity: return "Vorticity";
    case ViewMode::Speed: return "Speed";
    case ViewMode::Dye: return "Dye";
    }
    return "";
}

void viewSection(Model& m) {
    sectionHeader("VIEW");
    const float sp = ImGui::GetStyle().ItemSpacing.x;
    const float w = (ImGui::GetContentRegionAvail().x - 2.0f * sp) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine();
        ViewMode v = ViewMode(i);
        if (toggleButton(modeName(v), m.mode() == v, ImVec2(w, 0))) m.setMode(v);
    }
    auto picker = [&](const char* label, ColorSlot slot) {
        Color c = m.colors()[slot];
        if (colorPicker(label, c)) m.setColor(slot, c);
    };
    switch (m.mode()) {
    case ViewMode::Vorticity:
        picker("Clockwise", ColorSlot::Clockwise);
        picker("Neutral", ColorSlot::Neutral);
        picker("Counter-clockwise", ColorSlot::CounterClockwise);
        break;
    case ViewMode::Speed:
        picker("Slow", ColorSlot::Slow);
        picker("Fast", ColorSlot::Fast);
        break;
    case ViewMode::Dye:
        picker("Dye", ColorSlot::Dye);
        picker("Fluid", ColorSlot::Fluid);
        break;
    }
}

void reynoldsSection(const Model& m) {
    sectionHeader("REYNOLDS NUMBER");
    ReReadout re = m.reynolds();
    ImGui::PushFont(fonts().regular, 30.0f);
    ImGui::TextUnformatted(re.text.c_str());
    ImGui::PopFont();
    if (!re.valid) ImGui::SetItemTooltip("%s", re.reason.c_str());
}

void regimeSection(Model& m) {
    sectionHeader("FLOW REGIME");
    const float h = ImGui::GetFrameHeight() + S(4);
    for (const RegimePreset& p : kRegimes) {
        ImGui::PushID(int(p.regime));
        bool pressed = ImGui::Button("##regime", ImVec2(-FLT_MIN, h));
        ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        float ty = a.y + (h - ImGui::GetFontSize()) * 0.5f;
        dl->AddText(ImVec2(a.x + ImGui::GetStyle().FramePadding.x, ty), col::kText, p.name);
        char re[16];
        std::snprintf(re, sizeof re, "Re %d", p.targetRe);
        float tw = ImGui::CalcTextSize(re).x;
        dl->AddText(ImVec2(b.x - ImGui::GetStyle().FramePadding.x - tw, ty), col::kTextSecondary, re);
        if (pressed) m.applyRegime(p.regime);
        ImGui::PopID();
    }
}

void simulationSection(Model& m) {
    sectionHeader("SIMULATION");
    const float sp = ImGui::GetStyle().ItemSpacing.x;
    const float half = (ImGui::GetContentRegionAvail().x - sp) * 0.5f;
    if (ImGui::Button(m.running() ? "Pause" : "Run", ImVec2(half, 0))) m.toggleRun();
    ImGui::SameLine();
    ImGui::BeginDisabled(m.running());
    if (ImGui::Button("Step", ImVec2(half, 0))) m.requestStep();
    ImGui::EndDisabled();

    fieldLabel("Steps per frame");
    int spf = m.sim().stepsPerFrame;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::SliderInt("##spf", &spf, kMinStepsPerFrame, kMaxStepsPerFrame, "%d", ImGuiSliderFlags_AlwaysClamp))
        m.setStepsPerFrame(spf);

    fieldLabel("Inflow speed");
    float u = m.sim().u;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::SliderFloat("##u", &u, kMinInflow, kMaxInflow, "%.4f", ImGuiSliderFlags_AlwaysClamp))
        m.setInflow(u);

    fieldLabel("Viscosity");
    float nu = m.sim().nuSlider;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::SliderFloat("##nu", &nu, kMinNu, kMaxNu, "%#.4g",
                           ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_AlwaysClamp))  // 4 significant figures
        m.setViscosity(nu);

    fieldLabel("Resolution");
    static const char* rowLabels[] = {"256 Low", "384", "512 Medium", "768", "1024 Max"};
    int cur = 0;
    for (int i = 0; i < int(kRowOptions.size()); ++i)
        if (kRowOptions[size_t(i)] == m.sim().rows) cur = i;
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##rows", rowLabels[cur])) {
        for (int i = 0; i < int(kRowOptions.size()); ++i)
            if (ImGui::Selectable(rowLabels[i], i == cur)) m.setRows(kRowOptions[size_t(i)]);
        ImGui::EndCombo();
    }

    fieldLabel("Backend");
    const BackendInfo& be = m.backend();
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##backend", be.active == Backend::Cuda ? "CUDA" : "OpenGL")) {
        if (ImGui::Selectable("OpenGL", be.active == Backend::OpenGL)) m.requestBackend(Backend::OpenGL);
        if (be.cudaBuilt) {
            ImGui::BeginDisabled(!be.cudaUsable);
            if (ImGui::Selectable("CUDA", be.active == Backend::Cuda)) m.requestBackend(Backend::Cuda);
            ImGui::EndDisabled();
            if (!be.cudaUsable && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s", be.cudaReason.c_str());
        }
        ImGui::EndCombo();
    }
    if (!be.switchError.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, col::kTextSecondary);
        ImGui::TextWrapped("%s", be.switchError.c_str());
        ImGui::PopStyleColor();
    }

    // a change restarts the app
    fieldLabel("GPU");
    const GpuInfo& gpu = m.gpu();
    const char* current = gpu.choice >= 0 ? gpu.adapters[size_t(gpu.choice)].name.c_str() : "Auto";
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (ImGui::BeginCombo("##gpu", current)) {
        if (ImGui::Selectable("Auto", gpu.choice < 0)) m.requestGpu(-1);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Let Windows and the driver choose. Restarts WakeSim.");
        for (int i = 0; i < int(gpu.adapters.size()); ++i) {
            const GpuAdapter& a = gpu.adapters[size_t(i)];
            ImGui::PushID(i);
            ImGui::BeginDisabled(a.preference == kGpuPrefAuto);
            if (ImGui::Selectable(a.name.c_str(), gpu.choice == i)) m.requestGpu(i);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("%s", a.preference == kGpuPrefAuto ? a.reason.c_str() : "Restarts WakeSim on this GPU.");
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    ImGui::PushStyleColor(ImGuiCol_Text, col::kTextSecondary);
    ImGui::TextWrapped("In use: %s", gpu.renderer.empty() ? "unknown" : gpu.renderer.c_str());
    if (!gpu.error.empty()) ImGui::TextWrapped("%s", gpu.error.c_str());
    ImGui::PopStyleColor();
}

void addSection(Model& m) {
    sectionHeader("ADD OBJECT");
    const float sp = ImGui::GetStyle().ItemSpacing.x;
    const float w = (ImGui::GetContentRegionAvail().x - 2.0f * sp) / 3.0f;
    ImGui::BeginDisabled(m.atBodyLimit());
    if (ImGui::Button("Circle", ImVec2(w, 0))) m.addBody(BodyKind::Circle);
    ImGui::SameLine();
    if (ImGui::Button("Square", ImVec2(w, 0))) m.addBody(BodyKind::Square);
    ImGui::SameLine();
    if (ImGui::Button("Airfoil", ImVec2(w, 0))) m.addBody(BodyKind::Airfoil);
    ImGui::EndDisabled();
}

void drawToolsSection(Model& m) {
    sectionHeader("DRAW TOOLS");
    const bool drawing = m.drawing().has_value();
    const float sp = ImGui::GetStyle().ItemSpacing.x;
    const float w = (ImGui::GetContentRegionAvail().x - 2.0f * sp) / 3.0f;
    struct Chip {
        const char* label;
        Connector c;
    };
    const Chip chips[] = {{"Line", Connector::Line}, {"Arc L", Connector::ArcLeft}, {"Arc R", Connector::ArcRight}};
    ImGui::BeginDisabled(!drawing && m.atBodyLimit());
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine();
        bool on = drawing && m.activeConnector() == chips[i].c;
        if (toggleButton(chips[i].label, on, ImVec2(w, 0))) {
            if (drawing) m.setConnector(chips[i].c);
            else m.beginDrawing(chips[i].c);
        }
        markDrawExempt();
    }
    ImGui::EndDisabled();
    if (drawing) {
        int n = m.drawing()->pointCount();
        ImGui::PushStyleColor(ImGuiCol_Text, col::kTextSecondary);
        ImGui::Text(n == 1 ? "%d point" : "%d points", n);
        ImGui::PopStyleColor();
        const float half = (ImGui::GetContentRegionAvail().x - sp) * 0.5f;
        ImGui::BeginDisabled(!m.canFinishDrawing());
        if (ImGui::Button("Done", ImVec2(half, 0))) m.finishDrawing();
        markDrawExempt();
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(half, 0))) m.cancelDrawing();
        markDrawExempt();
    }
}

}

float panelLeft() { return g_left; }

void beginUi() { beginFrameExempt(); }

void drawPanel(Model& m) {
    animate(m);
    const ImVec2 disp = ImGui::GetIO().DisplaySize;
    const float inset = S(kInset);
    ImGui::SetNextWindowPos(ImVec2(g_left, inset));
    ImGui::SetNextWindowSize(ImVec2(S(kPanelWidth), std::max(disp.y - 2.0f * inset, S(100))));
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                                   ImGuiWindowFlags_NoNav;
    if (!ImGui::Begin("##panel", nullptr, flags)) {
        ImGui::End();
        return;
    }
    ImGui::PushFont(fonts().semibold, 20.0f);
    ImGui::TextUnformatted("WS");
    ImGui::PopFont();
    ImGui::Separator();

    // scrolls as a whole
    ImGui::BeginChild("##body", ImVec2(0, 0), ImGuiChildFlags_None, ImGuiWindowFlags_NoNav);
    viewSection(m);
    reynoldsSection(m);
    regimeSection(m);
    simulationSection(m);
    addSection(m);
    drawToolsSection(m);

    sectionHeader("OBJECTS");
    const ImGuiStyle& st = ImGui::GetStyle();
    const float footer = 2.0f * ImGui::GetFrameHeight() + 4.0f * st.ItemSpacing.y + S(6) + ImGui::GetFontSize();
    drawObjectList(m, ImGui::GetContentRegionAvail().y - footer);
    if (ImGui::Button("Clear all", ImVec2(-FLT_MIN, 0))) m.clearAll();

    sectionHeader("RESET");
    if (ImGui::Button("Reset", ImVec2(-FLT_MIN, 0))) m.resetAll();
    ImGui::EndChild();
    ImGui::End();
}

void endUi(Model& m) {
    // cancel on release, so the layout holds still
    if (!m.drawing()) g_cancelOnRelease = false;
    else if (nonExemptControlActivated()) g_cancelOnRelease = true;
    if (g_cancelOnRelease && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        g_cancelOnRelease = false;
        m.cancelDrawing();
    }
}

}
