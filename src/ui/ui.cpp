#include "ui/ui.h"

#include <algorithm>
#include <string>
#include <utility>

#include "core/hxn.h"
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

std::string displayName(const Neuron& neuron) {
    return neuron.label.empty() ? "neurone " + std::to_string(neuron.id) : neuron.label;
}

std::string signedText(std::int64_t number) {
    return (number < 0 ? "−" : "+") + std::to_string(number < 0 ? -number : number);
}

void copySelection(const AppState& state) {
    const Circuit part = partOf(state.circuit, state.selection);
    if (!part.neurons.empty()) ImGui::SetClipboardText(formatHxn(part).c_str());
}

Paste pasteFromClipboard() {
    const char* text = ImGui::GetClipboardText();
    return {text ? text : ""};
}

void openFind(UiState& ui) {
    ui.finding = true;
    ui.focusFind = true;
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
    set(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 0x90));
    set(ImGuiCol_Border, color::kOutline);
}

namespace {

void handleShortcuts(const AppState& state, UiState& ui, ActionQueue& actions) {
    // Typing in a field, an open menu or a question come first.
    if (ImGui::GetIO().WantTextInput ||
        ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        return;
    }
    const auto on = [&](ImGuiKeyChord chord, Action action) {
        if (ImGui::IsKeyChordPressed(chord)) actions.push_back(std::move(action));
    };
    on(ImGuiMod_Ctrl | ImGuiKey_N, Leave{Leaving::New});
    on(ImGuiMod_Ctrl | ImGuiKey_O, Leave{Leaving::Open});
    on(ImGuiMod_Ctrl | ImGuiKey_S, Save{});
    on(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S, SaveAs{});
    on(ImGuiMod_Ctrl | ImGuiKey_Z, Undo{});
    on(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z, Redo{});
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C)) copySelection(state);
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_V)) actions.push_back(pasteFromClipboard());
    if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_F)) openFind(ui);
    on(ImGuiMod_Ctrl | ImGuiKey_D, Duplicate{});
    if (state.placing) {
        on(ImGuiKey_Escape, CancelPlacing{});
    } else if (ImGui::IsKeyChordPressed(ImGuiKey_Escape)) {
        ui.drawing = false;
    }
    if (ImGui::IsKeyChordPressed(ImGuiKey_D)) ui.drawing = !ui.drawing;
    on(ImGuiKey_Delete, DeleteSelection{});
    on(ImGuiKey_R, ReverseSelection{});
    on(ImGuiKey_S, PulseSelection{});
}

void drawQuestion(const AppState& state, ActionQueue& actions) {
    constexpr const char* kTitle = "Modifiche non salvate";
    if (state.leaving && !ImGui::IsPopupOpen(kTitle)) ImGui::OpenPopup(kTitle);
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport.GetCenter(), ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{20, 18});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{10, 18});
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{14, 8});
    if (ImGui::BeginPopupModal(kTitle, nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoTitleBar)) {
        const std::string name =
            state.path.empty() ? "questo circuito" : state.path.filename().string();
        ImGui::TextUnformatted(("Salvare le modifiche a " + name + "?").c_str());
        if (!state.message.empty()) ImGui::TextUnformatted(state.message.c_str());
        if (ImGui::Button("Salva")) actions.push_back(Save{});
        ImGui::SameLine();
        if (ImGui::Button("Non salvare")) actions.push_back(DiscardChanges{});
        ImGui::SameLine();
        if (ImGui::Button("Annulla") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            actions.push_back(StayHere{});
        }
        if (!state.leaving) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(4);
}

}  // namespace

void drawUi(const AppState& state, UiState& ui, ActionQueue& actions) {
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport.Pos);
    ImGui::SetNextWindowSize(viewport.Size);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{8, 0});
    ImGui::Begin("Hexaxon", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    handleShortcuts(state, ui, actions);
    drawToolbar(state, ui, actions);

    // The inspector comes first: a field being typed is confirmed before the
    // click that leaves it reaches the canvas.
    const float inspector = std::clamp(viewport.Size.x * 0.3f, 220.0f, 360.0f);
    const float top = ImGui::GetCursorPosY();
    ImGui::SetCursorPos({viewport.Size.x - inspector, top});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kPanel);
    ImGui::BeginChild("inspector", {inspector, 0});
    ImGui::PopStyleColor();
    drawInspector(state, ui, actions);
    ImGui::EndChild();

    ImGui::SetCursorPos({0, top});
    const float width = viewport.Size.x - inspector - kSeparator;
    const float raster = std::clamp(viewport.Size.y * 0.276f, 130.0f, 360.0f);
    constexpr ImGuiWindowFlags kFixed =
        ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoScrollbar;
    ImGui::BeginChild("canvas area", {width, viewport.Size.y - top - raster - kSeparator}, 0, kFixed);
    drawCanvas(state, ui, actions);
    ImGui::EndChild();

    ImGui::SetCursorPos({0, viewport.Size.y - raster});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kPanel);
    ImGui::BeginChild("raster area", {width, raster}, 0, kFixed);
    ImGui::PopStyleColor();
    drawRaster(state, ui, actions);
    ImGui::EndChild();

    drawQuestion(state, actions);
    ImGui::End();
    ImGui::PopStyleVar();
}

}  // namespace hexaxon
