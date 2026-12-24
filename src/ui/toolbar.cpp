#include <algorithm>
#include <string>

#include "ui/panels.h"

namespace hexaxon {

namespace {

std::string speedName(int speed) {
    if (speed == kMaximumSpeed) return "massima";
    return std::to_string(speed) + (speed == 1 ? " passo/s" : " passi/s");
}

bool button(const char* name, bool active) {
    if (active) ImGui::PushStyleColor(ImGuiCol_Button, color::kActive);
    const bool clicked = ImGui::Button(name, {78, 30});
    if (active) ImGui::PopStyleColor();
    return clicked;
}

void dimText(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, color::kDimText);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

}  // namespace

void drawToolbar(const AppState& state, UiState& ui, ActionQueue& actions) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kPanel);
    ImGui::BeginChild("toolbar", {0, kToolbarHeight});
    ImGui::PopStyleColor();

    // In a narrow window the buttons move left and the speed loses its name.
    const float width = ImGui::GetWindowWidth();
    const float buttons = std::clamp(width - 602, 110.0f, 200.0f);
    const bool narrow = width < 840;

    // Everything is 30 pixels high, centered in the bar.
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{10, 8});
    ImGui::SetCursorPos({16, 9});
    ImGui::AlignTextToFramePadding();
    const ImVec2 corner = ImGui::GetWindowPos();
    ImGui::PushClipRect(corner, {corner.x + buttons - 8, corner.y + kToolbarHeight}, true);
    dimText(state.fileName.empty() ? "nessun file" : state.fileName.c_str());
    ImGui::PopClipRect();

    ImGui::SameLine(buttons);
    if (button("Avvia", state.running)) actions.push_back(Run{});
    ImGui::SameLine();
    if (button("Pausa", !state.running)) actions.push_back(Pause{});
    ImGui::SameLine();
    if (button("Passo", false)) actions.push_back(StepOnce{});
    ImGui::SameLine();
    if (button("Azzera", false)) actions.push_back(Reset{});

    ImGui::SameLine(buttons + (narrow ? 352 : 360));
    const std::int64_t t = state.session.lastStep();
    ImGui::PushFont(ui.bold, 0);
    ImGui::PushStyleColor(ImGuiCol_Text, color::kSpike);
    ImGui::TextUnformatted(("t = " + (t < 0 ? std::string("—") : std::to_string(t))).c_str());
    ImGui::PopStyleColor();
    ImGui::PopFont();

    if (narrow) {
        ImGui::SameLine(std::max(buttons + 456, width - 146));
    } else {
        ImGui::SameLine(buttons + 490);
        dimText("velocità");
        ImGui::SameLine();
    }
    ImGui::SetNextItemWidth(130);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{10, 10});
    const bool open = ImGui::BeginCombo("##speed", speedName(state.speed).c_str(),
                                        ImGuiComboFlags_HeightLargest);
    ImGui::PopStyleVar(2);
    if (open) {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{8, 8});
        for (const int speed : kSpeeds) {
            if (ImGui::Selectable(speedName(speed).c_str(), speed == state.speed)) {
                actions.push_back(SetSpeed{speed});
            }
        }
        ImGui::PopStyleVar();
        ImGui::EndCombo();
    }
    ImGui::EndChild();
}

}  // namespace hexaxon
