#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include "ui/panels.h"

namespace hexaxon {

namespace {

void drawGrid(const View& view, ImDrawList& drawList) {
    const double alpha = visibility(view.camera.scale, 14, 28);
    if (alpha == 0) return;
    const Point topLeft = toPlane(view.camera, view.fromCenter(view.min));
    const Point bottomRight = toPlane(view.camera, view.fromCenter(view.max));
    const float radius = std::clamp(view.pixels(0.025), 1.0f, 4.0f);
    const ImU32 dot = withAlpha(color::kGridDot, alpha);
    const double rowHeight = std::numbers::sqrt3 / 2;
    const int lastRow = static_cast<int>(std::floor(bottomRight.y / rowHeight));
    for (int r = static_cast<int>(std::ceil(topLeft.y / rowHeight)); r <= lastRow; ++r) {
        const int lastColumn = static_cast<int>(std::floor(bottomRight.x - r / 2.0));
        for (int q = static_cast<int>(std::ceil(topLeft.x - r / 2.0)); q <= lastColumn; ++q) {
            drawList.AddCircleFilled(view.toScreen(toPlane(Hex{q, r})), radius, dot, 8);
        }
    }
}

void drawMessage(const AppState& state, const View& view, ImDrawList& drawList) {
    if (state.message.empty()) return;
    const ImVec2 corner{view.max.x, view.min.y + 32};
    drawList.AddRectFilled(view.min, corner, color::kError);
    drawList.AddText({view.min.x + 16, view.min.y + 8}, color::kText, state.message.c_str());
}

void drawMode(const AppState& state, const UiState& ui, const View& view, ImDrawList& drawList) {
    const Mode mode = currentMode(state, ui);
    const bool special = ui.drawing || state.placing;
    ImGui::PushFont(ui.bold, 0);
    const ImVec2 name = ImGui::CalcTextSize(mode.name);
    ImGui::PopFont();
    const ImVec2 hint = ImGui::CalcTextSize(mode.hint);
    const ImVec2 min{view.min.x + 12, view.max.y - 12 - name.y - 12};
    const ImVec2 max{min.x + 10 + name.x + 10 + hint.x + 10, view.max.y - 12};
    drawList.AddRectFilled(min, max, special ? color::kActive : color::kPanel, 4);
    drawList.AddText(ui.bold, ImGui::GetFontSize(), {min.x + 10, min.y + 6}, color::kText, mode.name);
    drawList.AddText({min.x + 10 + name.x + 10, min.y + 6}, special ? color::kText : color::kDimText, mode.hint);
}

void moveCamera(const View& view, ActionQueue& actions) {
    const ImGuiIO& io = ImGui::GetIO();
    const bool panning = ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0) ||
                         (ImGui::IsKeyDown(ImGuiKey_Space) &&
                          ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0));
    if (ImGui::IsItemActive() && panning && (io.MouseDelta.x != 0 || io.MouseDelta.y != 0)) {
        actions.push_back(PanCamera{{io.MouseDelta.x, io.MouseDelta.y}});
    }
    if (ImGui::IsItemHovered() && io.MouseWheel != 0) {
        actions.push_back(ZoomCamera{std::pow(1.15, io.MouseWheel), view.fromCenter(io.MousePos)});
    }
}

// Here and not with the other shortcuts because it needs the canvas size.
void moveSelection(const UiState& ui, Point canvasSize, ActionQueue& actions) {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || io.KeyMods != ImGuiMod_None || ui.gesture.kind != Gesture::Kind::None ||
        ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
        return;
    }
    // Holding the key goes on.
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) actions.push_back(SelectNext{true, canvasSize});
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) actions.push_back(SelectNext{false, canvasSize});
}

// Over the canvas: a window of its own, so that the canvas does not see its clicks.
void drawFind(UiState& ui, const View& view, ActionQueue& actions) {
    if (!ui.finding) return;
    constexpr float kWidth = 260;
    ImGui::SetCursorScreenPos({view.max.x - kWidth - 12, view.min.y + 44});
    ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kPanel);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{10, 8});
    ImGui::BeginChild("find", {kWidth, 46}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::SetCursorPos({8, 8});
    ImGui::SetNextItemWidth(kWidth - 16);
    if (ui.focusFind) ImGui::SetKeyboardFocusHere();
    ui.focusFind = false;
    const std::string before = ui.findText;
    const bool enter = ImGui::InputTextWithHint("##label", "Trova un'etichetta", &ui.findText,
                                                ImGuiInputTextFlags_EnterReturnsTrue |
                                                    ImGuiInputTextFlags_AutoSelectAll);
    if (ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        ui.finding = false;
    } else if (enter) {
        actions.push_back(FindNeuron{ui.findText, true});
        ui.focusFind = true;  // Enter again for the next one
    } else if (ui.findText != before) {
        actions.push_back(FindNeuron{ui.findText, false});
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

}  // namespace

Mode currentMode(const AppState& state, const UiState& ui) {
    // Placing comes first, as it does for clicks.
    if (state.placing) return {"Posa", "clic: posa · Esc: annulla"};
    if (ui.drawing) return {"Disegna", "clic: crea un neurone · Esc: esci"};
    return {"Selezione", "clic: seleziona · D: disegna"};
}

void drawCanvas(const AppState& state, UiState& ui, ActionQueue& actions) {
    if (ui.shapeRevision != state.revision) {
        ui.shape = shapeOf(state.circuit);
        ui.shapeRevision = state.revision;
    }

    const ImVec2 min = ImGui::GetCursorScreenPos();
    const ImVec2 size = ImGui::GetContentRegionAvail();
    if (size.x < 1 || size.y < 1) return;
    const View view{state.camera, min, {min.x + size.x, min.y + size.y}};
    ImGui::InvisibleButton("canvas", size,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    if (needsFit(state, {size.x, size.y})) actions.push_back(FitCamera{{size.x, size.y}});
    moveCamera(view, actions);
    handleGestures(state, ui, view, actions);
    moveSelection(ui, {size.x, size.y}, actions);

    ImDrawList& drawList = *ImGui::GetWindowDrawList();
    drawList.PushClipRect(view.min, view.max, true);
    drawGrid(view, drawList);
    drawCircuit(state, ui, shapeToDraw(state, ui, view), view, drawList);
    drawGesture(state, ui, view, drawList);
    drawMode(state, ui, view, drawList);
    drawMessage(state, view, drawList);
    drawList.PopClipRect();
    drawFind(ui, view, actions);
}

}  // namespace hexaxon
