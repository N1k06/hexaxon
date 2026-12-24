#include "ui/ui.h"

#include <algorithm>

#include "dejavu_sans.inc"
#include "dejavu_sans_bold.inc"
#include "ui/panels.h"

namespace hexaxon {

ImU32 withAlpha(ImU32 color, double alpha) {
    const auto a = static_cast<ImU32>(((color >> IM_COL32_A_SHIFT) & 0xff) * alpha + 0.5);
    return (color & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
}

double visibility(double scale, double gone, double full) {
    return std::clamp((scale - gone) / (full - gone), 0.0, 1.0);
}

void setUpUi(UiState& ui) {
    ImFontAtlas& fonts = *ImGui::GetIO().Fonts;
    ui.regular = fonts.AddFontFromMemoryCompressedTTF(dejavu_sans_compressed_data,
                                                      dejavu_sans_compressed_size);
    ui.bold = fonts.AddFontFromMemoryCompressedTTF(dejavu_sans_bold_compressed_data,
                                                   dejavu_sans_bold_compressed_size);

    ImGuiStyle& style = ImGui::GetStyle();
    style.FontSizeBase = 14;
    style.WindowRounding = 0;
    style.WindowBorderSize = 0;
    style.WindowPadding = {0, 0};
    const auto set = [&](ImGuiCol item, ImU32 color) {
        style.Colors[item] = ImGui::ColorConvertU32ToFloat4(color);
    };
    set(ImGuiCol_Text, color::kText);
    set(ImGuiCol_PopupBg, color::kPanel);
    set(ImGuiCol_WindowBg, color::kBackground);
    set(ImGuiCol_Button, color::kButton);
    set(ImGuiCol_ButtonHovered, color::kActive);
    set(ImGuiCol_ButtonActive, color::kActive);
    set(ImGuiCol_FrameBg, color::kButton);
    set(ImGuiCol_FrameBgHovered, color::kActive);
    set(ImGuiCol_Header, color::kActive);
    set(ImGuiCol_HeaderHovered, color::kActive);
}

void drawUi(const AppState& state, UiState& ui, ActionQueue& actions) {
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport.Pos);
    ImGui::SetNextWindowSize(viewport.Size);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{8, 0});
    ImGui::Begin("Hexaxon", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings);
    drawToolbar(state, ui, actions);
    drawCanvas(state, ui, actions);
    ImGui::End();
    ImGui::PopStyleVar();
}

}  // namespace hexaxon
