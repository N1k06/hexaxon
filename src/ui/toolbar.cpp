#include <string>
#include <utility>

#include "ui/panels.h"

namespace hexaxon {

namespace {

std::string speedName(int speed) {
    if (speed == kMaximumSpeed) return "massima";
    return std::to_string(speed) + (speed == 1 ? " passo/s" : " passi/s");
}

bool button(const char* name, bool active, float width) {
    if (active) ImGui::PushStyleColor(ImGuiCol_Button, color::kActive);
    const bool clicked = ImGui::Button(name, {width, 30});
    if (active) ImGui::PopStyleColor();
    return clicked;
}

void dimText(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, color::kDimText);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

void drawMenus(const AppState& state, UiState& ui, ActionQueue& actions) {
    const bool neurons = !state.selection.neurons.empty();
    const bool synapses = !state.selection.synapses.empty();
    const auto item = [&](const char* name, const char* shortcut, bool enabled, Action action) {
        if (ImGui::MenuItem(name, shortcut, false, enabled)) actions.push_back(std::move(action));
    };
    const auto menu = [](const char* name, auto content) {
        if (ImGui::Button(name, {0, 30})) ImGui::OpenPopup(name);
        const ImVec2 below{ImGui::GetItemRectMin().x, ImGui::GetItemRectMax().y + 4};
        ImGui::SetNextWindowPos(below);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{12, 10});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{16, 10});
        if (ImGui::BeginPopup(name)) {
            content();
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(2);
        ImGui::SameLine();
    };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{0, 0});
    ImGui::PushStyleColor(ImGuiCol_Button, color::kPanel);
    menu("File", [&] {
        item("Nuovo", ui.browser ? nullptr : "Ctrl+N", true, Leave{Leaving::New});
        item("Apri…", "Ctrl+O", true, Leave{Leaving::Open});
        if (!ui.examples.empty() && ImGui::BeginMenu("Esempi")) {
            for (const std::filesystem::path& path : ui.examples) {
                item(path.stem().string().c_str(), nullptr, true, Leave{Leaving::Open, path});
            }
            ImGui::EndMenu();
        }
        item("Inserisci circuito…", nullptr, true, Insert{});
        item("Salva", "Ctrl+S", true, Save{});
        item("Salva con nome…", "Ctrl+Shift+S", true, SaveAs{});
    });
    menu("Modifica", [&] {
        item("Annulla", "Ctrl+Z", state.history.canUndo(), Undo{});
        item("Ripeti", "Ctrl+Shift+Z", state.history.canRedo(), Redo{});
        if (ImGui::MenuItem("Copia", "Ctrl+C", false, neurons)) copySelection(state);
        if (ImGui::MenuItem("Incolla", "Ctrl+V")) {
            if (ui.browser) {
                ui.pasteRequested = true;
            } else {
                actions.push_back(pasteFromClipboard());
            }
        }
        item("Duplica", "Ctrl+D", neurons, Duplicate{});
        if (ImGui::MenuItem("Trova…", "Ctrl+F")) openFind(ui);
        ImGui::MenuItem("Disegna", "D", &ui.drawing);
        item("Inverti", "R", synapses, ReverseSelection{});
        item("Elimina", "Canc", neurons || synapses, DeleteSelection{});
    });
    menu("Vista", [&] { item("Adatta", nullptr, true, ShowAll{}); });
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

}  // namespace

void drawToolbar(const AppState& state, UiState& ui, ActionQueue& actions) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, color::kPanel);
    ImGui::BeginChild("toolbar", {0, kToolbarHeight});
    ImGui::PopStyleColor();

    // Positions from docs/canvas.png. A narrow window drops the names, which
    // are also in its title, and squeezes the rest.
    const bool narrow = ImGui::GetWindowWidth() < 1270;
    const float buttonWidth = narrow ? 64 : 78;

    // Everything is 30 pixels high, centered in the bar.
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{narrow ? 7.0f : 10.0f, 8});
    ImGui::SetCursorPos({6, 9});
    drawMenus(state, ui, actions);

    if (!narrow) {
        ImGui::SameLine(250);
        const ImVec2 corner = ImGui::GetWindowPos();
        ImGui::PushClipRect(corner, {corner.x + 470, corner.y + kToolbarHeight}, true);
        ImGui::AlignTextToFramePadding();
        const std::string name = state.path.empty() ? "senza nome" : state.path.filename().string();
        dimText((name + (state.modified ? " •" : "")).c_str());
        ImGui::PopClipRect();
    }

    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2{narrow ? 4.0f : 8.0f, 0});
    ImGui::SameLine(narrow ? 178 : 480);
    if (button("Avvia", state.running, buttonWidth)) actions.push_back(Run{});
    ImGui::SameLine();
    if (button("Pausa", !state.running, buttonWidth)) actions.push_back(Pause{});
    ImGui::SameLine();
    if (button("Passo", false, buttonWidth)) actions.push_back(StepOnce{});
    ImGui::SameLine();
    if (button("Azzera", false, buttonWidth)) actions.push_back(Reset{});
    ImGui::PopStyleVar();

    ImGui::SameLine(narrow ? 460 : 850);
    ImGui::AlignTextToFramePadding();
    const std::int64_t t = state.session.lastStep();
    ImGui::PushFont(ui.bold, 0);
    ImGui::PushStyleColor(ImGuiCol_Text, color::kSpike);
    ImGui::TextUnformatted(("t = " + (t < 0 ? std::string("—") : std::to_string(t))).c_str());
    ImGui::PopStyleColor();
    ImGui::PopFont();

    ImGui::SameLine(narrow ? 580 : 960);
    if (!narrow) {
        dimText("velocità");
        ImGui::SameLine();
    }
    ImGui::SetNextItemWidth(narrow ? 122 : 130);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{10, 10});
    const bool open = ImGui::BeginCombo("##speed", speedName(state.speed).c_str(),
                                        ImGuiComboFlags_HeightLargest);
    ImGui::PopStyleVar();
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

    ImGui::SameLine(narrow ? 710 : 1172);
    if (button("Disegna", ui.drawing, buttonWidth)) ui.drawing = !ui.drawing;
    ImGui::PopStyleVar();
    ImGui::EndChild();
}

}  // namespace hexaxon
