#include "Style.h"

#include <imgui.h>

#include "embed/embed_inter_regular_ttf.h"
#include "embed/embed_inter_semibold_ttf.h"

namespace wakesim::ui {
namespace {

Fonts g_fonts;
float g_scale = 1.0f;

ImVec4 c4(std::uint32_t c) { return ImGui::ColorConvertU32ToFloat4(c); }

}

void loadFonts() {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    // imgui only reads this
    g_fonts.regular = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(embed_inter_regular_ttf),
                                                     int(embed_inter_regular_ttf_size), kBodyFontPx, &cfg);
    ImFontConfig cfg2;
    cfg2.FontDataOwnedByAtlas = false;
    g_fonts.semibold = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(embed_inter_semibold_ttf),
                                                      int(embed_inter_semibold_ttf_size), kHeaderFontPx, &cfg2);
    io.FontDefault = g_fonts.regular;
}

const Fonts& fonts() { return g_fonts; }
float scale() { return g_scale; }

void applyStyle(float contentScale) {
    g_scale = contentScale;
    ImGuiStyle s;  // fresh, so scaling never compounds
    ImGui::StyleColorsDark(&s);

    s.WindowRounding = 10.0f;
    s.ChildRounding = 6.0f;
    s.FrameRounding = 6.0f;
    s.PopupRounding = 6.0f;
    s.GrabRounding = 6.0f;
    s.ScrollbarRounding = 6.0f;
    s.TabRounding = 6.0f;
    s.WindowBorderSize = 1.0f;
    s.ChildBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    s.PopupBorderSize = 1.0f;
    s.WindowPadding = ImVec2(14, 12);
    s.FramePadding = ImVec2(8, 5);
    s.ItemSpacing = ImVec2(8, 6);
    s.ItemInnerSpacing = ImVec2(6, 4);
    s.ScrollbarSize = 10.0f;
    s.GrabMinSize = 10.0f;
    s.FontSizeBase = kBodyFontPx;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = c4(col::kText);
    c[ImGuiCol_TextDisabled] = c4(col::kTextSecondary);
    c[ImGuiCol_WindowBg] = c4(col::kPanelBg);
    c[ImGuiCol_ChildBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_PopupBg] = c4(col::rgba(0x12, 0x13, 0x16, 0.96f));
    c[ImGuiCol_Border] = c4(col::kBorder);
    c[ImGuiCol_BorderShadow] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_FrameBg] = c4(col::kWidget);
    c[ImGuiCol_FrameBgHovered] = c4(col::kWidgetHover);
    c[ImGuiCol_FrameBgActive] = c4(col::kWidgetActive);
    c[ImGuiCol_Button] = c4(col::kWidget);
    c[ImGuiCol_ButtonHovered] = c4(col::kWidgetHover);
    c[ImGuiCol_ButtonActive] = c4(col::kWidgetActive);
    c[ImGuiCol_Header] = c4(col::kSelected);
    c[ImGuiCol_HeaderHovered] = c4(col::kWidgetHover);
    c[ImGuiCol_HeaderActive] = c4(col::kWidgetActive);
    c[ImGuiCol_SliderGrab] = c4(col::rgba(255, 255, 255, 0.26f));
    c[ImGuiCol_SliderGrabActive] = c4(col::rgba(255, 255, 255, 0.40f));
    c[ImGuiCol_CheckMark] = c4(col::kText);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab] = c4(col::rgba(255, 255, 255, 0.14f));
    c[ImGuiCol_ScrollbarGrabHovered] = c4(col::rgba(255, 255, 255, 0.22f));
    c[ImGuiCol_ScrollbarGrabActive] = c4(col::rgba(255, 255, 255, 0.30f));
    c[ImGuiCol_Separator] = c4(col::kBorder);
    c[ImGuiCol_SeparatorHovered] = c4(col::kWidgetHover);
    c[ImGuiCol_SeparatorActive] = c4(col::kWidgetActive);
    c[ImGuiCol_ResizeGrip] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripActive] = ImVec4(0, 0, 0, 0);
    c[ImGuiCol_Tab] = c4(col::kWidget);
    c[ImGuiCol_TabHovered] = c4(col::kWidgetHover);
    c[ImGuiCol_TabSelected] = c4(col::kSelected);
    c[ImGuiCol_TitleBg] = c4(col::kPanelBg);
    c[ImGuiCol_TitleBgActive] = c4(col::kPanelBg);
    c[ImGuiCol_TitleBgCollapsed] = c4(col::kPanelBg);
    c[ImGuiCol_TextSelectedBg] = c4(col::kSelected);
    c[ImGuiCol_NavCursor] = c4(col::rgba(255, 255, 255, 0.5f));
    c[ImGuiCol_ModalWindowDimBg] = ImVec4(0, 0, 0, 0.35f);
    c[ImGuiCol_PlotLines] = c4(col::kTextSecondary);
    c[ImGuiCol_PlotHistogram] = c4(col::kTextSecondary);

    s.ScaleAllSizes(contentScale);
    s.FontScaleDpi = contentScale;  // rebakes glyphs
    ImGui::GetStyle() = s;
}

}
