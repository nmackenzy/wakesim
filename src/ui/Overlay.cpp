#include "Overlay.h"

#include <imgui.h>

#include <vector>

#include "Style.h"
#include "Widgets.h"

namespace wakesim::ui {
namespace {

constexpr ImU32 kLine = IM_COL32(0xee, 0xf1, 0xf7, 255);

ImU32 withAlpha(ImU32 c, float a) { return (c & 0x00ffffffu) | (ImU32(a * 255.0f + 0.5f) << 24); }

ImU32 rgb(const Color& c, float k = 1.0f) {
    return IM_COL32(int(c[0] * k * 255.0f + 0.5f), int(c[1] * k * 255.0f + 0.5f), int(c[2] * k * 255.0f + 0.5f), 255);
}

std::vector<ImVec2> g_pts;     // reused
std::vector<ImVec2> g_shadow;

void toScreen(const ViewMap& v, std::span<const Vec2> local, const Transform2& t) {
    // imgui fills need clockwise
    const size_t n = local.size();
    g_pts.resize(n);
    for (size_t i = 0; i < n; ++i) {
        Vec2 s = v.toScreen(t.apply(local[n - 1 - i]));
        g_pts[i] = ImVec2(s.x, s.y);
    }
}

void toScreen(const ViewMap& v, std::span<const Vec2> world) {
    g_pts.resize(world.size());
    for (size_t i = 0; i < world.size(); ++i) {
        Vec2 s = v.toScreen(world[i]);
        g_pts[i] = ImVec2(s.x, s.y);
    }
}

void offset(std::vector<ImVec2>& pts, float dy) {
    for (ImVec2& p : pts) p.y += dy;
}

}

void drawOverlay(const Model& m, const ViewMap& view) {
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const PixelRect& r = view.rect;
    dl->PushClipRect(ImVec2(r.x, r.y), ImVec2(r.x + r.w, r.y + r.h), true);

    for (const Body& b : m.bodies()) {
        toScreen(view, b.outline, b.transform());
        dl->AddConcavePolyFilled(g_pts.data(), int(g_pts.size()), rgb(b.color));
        dl->AddPolyline(g_pts.data(), int(g_pts.size()), rgb(b.color, 0.8f), S(1.0f), ImDrawFlags_Closed);
    }

    // shadow, then outline
    if (m.selected() >= 0 && m.selected() < int(m.bodies().size())) {
        const Body& b = m.bodies()[size_t(m.selected())];
        toScreen(view, b.outline, b.transform());
        std::vector<ImVec2>& sh = g_shadow;
        sh.assign(g_pts.begin(), g_pts.end());
        offset(sh, S(3.0f));
        dl->AddPolyline(sh.data(), int(sh.size()), IM_COL32(0, 0, 0, 31), S(4.0f), ImDrawFlags_Closed);
        offset(sh, -S(1.5f));
        dl->AddPolyline(sh.data(), int(sh.size()), IM_COL32(0, 0, 0, 64), S(4.0f), ImDrawFlags_Closed);
        dl->AddPolyline(g_pts.data(), int(g_pts.size()), kLine, S(2.4f), ImDrawFlags_Closed);
    }

    // temporary obstacle
    if (m.tempObstacle()) {
        toScreen(view, m.tempOutline(), Transform2{*m.tempObstacle(), 1.0f, 0.0f});
        dl->AddConcavePolyFilled(g_pts.data(), int(g_pts.size()), rgb(kDefaultBodyColor));
        dashedPolyline(dl, g_pts, true, kLine, S(3.2f), S(6.0f), S(4.0f));
    }

    // drawing preview
    if (m.drawing()) {
        const Drawing& d = *m.drawing();
        for (const Polyline& seg : d.segments()) {
            toScreen(view, seg);
            dl->AddPolyline(g_pts.data(), int(g_pts.size()), kLine, S(1.5f), ImDrawFlags_None);
        }
        Model::DrawPreview pv = m.drawPreview();
        if (pv.active) {
            toScreen(view, pv.points);
            if (pv.valid)
                dl->AddPolyline(g_pts.data(), int(g_pts.size()), withAlpha(kLine, 0.9f), S(1.5f), ImDrawFlags_None);
            else
                dashedPolyline(dl, g_pts, false, withAlpha(kLine, 0.4f), S(1.5f), S(5.0f), S(4.0f));
        }
        const auto& v = d.vertices();
        for (size_t i = 1; i < v.size(); ++i) {
            Vec2 s = view.toScreen(v[i]);
            dl->AddCircleFilled(ImVec2(s.x, s.y), S(3.0f), kLine);
        }
        if (!v.empty()) {
            Vec2 s = view.toScreen(v[0]);
            if (pv.snapping) dl->AddCircleFilled(ImVec2(s.x, s.y), S(5.0f), kLine);
            else dl->AddCircle(ImVec2(s.x, s.y), S(5.0f), kLine, 0, S(1.5f));
        }
    }
    dl->PopClipRect();
}

}
