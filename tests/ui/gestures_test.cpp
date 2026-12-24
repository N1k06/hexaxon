// The whole interface, driven by mouse and keyboard events. ImGui runs without
// a window: nothing is shown and no GPU is needed.
#include <doctest/doctest.h>
#include <imgui.h>

#include "core/hxn.h"
#include "ui/ui.h"

using namespace hexaxon;

namespace {

class Screen {
public:
    AppState state;

    Screen() {
        context_ = ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = {1600, 1000};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        setUpUi(ui_);
        frames(3);
    }
    ~Screen() {
        for (ImTextureData* texture : ImGui::GetPlatformIO().Textures) {
            texture->SetTexID(ImTextureID_Invalid);
            texture->SetStatus(ImTextureStatus_Destroyed);
        }
        ImGui::DestroyContext(context_);
    }

    void frames(int count = 1) {
        for (int i = 0; i < count; ++i) {
            ImGui::GetIO().DeltaTime = 1.0f / 60;
            ImGui::NewFrame();
            ActionQueue actions;
            drawUi(state, ui_, actions);
            for (const Action& action : actions) update(state, action);
            ImGui::Render();
            for (ImTextureData* texture : ImGui::GetPlatformIO().Textures) {
                if (texture->Status == ImTextureStatus_OK) continue;
                const bool gone = texture->Status == ImTextureStatus_WantDestroy;
                texture->SetTexID(gone ? ImTextureID_Invalid : ImTextureID{1});
                texture->SetStatus(gone ? ImTextureStatus_Destroyed : ImTextureStatus_OK);
            }
        }
    }

    // Long enough for the next click not to be a double click.
    void rest() { frames(30); }

    void moveTo(ImVec2 p) {
        ImGui::GetIO().AddMousePosEvent(p.x, p.y);
        frames();
    }
    void button(bool down) {
        ImGui::GetIO().AddMouseButtonEvent(0, down);
        frames(2);
    }
    void click(ImVec2 p) {
        moveTo(p);
        button(true);
        button(false);
    }
    void doubleClick(ImVec2 p) {
        click(p);
        click(p);
        rest();
    }
    void drag(ImVec2 a, ImVec2 b) {
        moveTo(a);
        button(true);
        moveTo({(a.x + b.x) / 2, (a.y + b.y) / 2});
        moveTo(b);
        button(false);
        rest();
    }
    void hold(ImGuiKey key, bool down) {
        ImGui::GetIO().AddKeyEvent(key, down);
        frames();
    }
    void press(ImGuiKey key, std::initializer_list<ImGuiKey> modifiers = {}) {
        for (const ImGuiKey m : modifiers) hold(m, true);
        hold(key, true);
        hold(key, false);
        for (const ImGuiKey m : modifiers) hold(m, false);
    }
    void type(const char* text) {
        ImGui::GetIO().AddInputCharactersUTF8(text);
        frames(2);
    }

    // Canvas: x from 0 to 1238, y from 48 to 722. The raster starts at y = 724.
    ImVec2 at(Point p) const {
        const Point s = toScreen(state.camera, p);
        return {static_cast<float>(619 + s.x), static_cast<float>(385 + s.y)};
    }
    ImVec2 at(Hex h) const { return at(toPlane(h)); }
    ImVec2 border(Hex h, int side = 0) const {
        const Point c = toPlane(h);
        const Point n = sideNormal(side);
        return at(Point{c.x + n.x * 0.3, c.y + n.y * 0.3});
    }

    // Row of the inspector for neurons or for synapses.
    int rasterRow() const { return ui_.rasterRow; }

    // Middle of a cell of the raster.
    ImVec2 cell(int column, int row) const {
        return {104.0f + 24.5f * static_cast<float>(column), 772.0f + 27.0f * static_cast<float>(row)};
    }

    void setField(float y, const char* text) {
        click({1500, y});
        press(ImGuiKey_A, {ImGuiMod_Ctrl});
        type(text);
        press(ImGuiKey_Enter);
        rest();
    }

private:
    ImGuiContext* context_;
    UiState ui_;
};

const std::vector<Synapse>& synapses(const Screen& s) { return s.state.circuit.synapses; }

}  // namespace

TEST_CASE("double click creates a neuron, Ctrl avoids the contact") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    REQUIRE(s.state.circuit.neurons.size() == 1);
    CHECK(s.state.circuit.neurons[0].position == Hex{0, 0});
    s.doubleClick(s.at(Hex{0, 0}));  // occupied
    CHECK(s.state.circuit.neurons.size() == 1);
    s.doubleClick(s.at(Hex{1, 0}));
    CHECK(synapses(s) == std::vector<Synapse>{{1, 2, 1, 1}});
    s.hold(ImGuiMod_Ctrl, true);
    s.doubleClick(s.at(Hex{2, 0}));
    s.hold(ImGuiMod_Ctrl, false);
    CHECK(s.state.circuit.neurons.size() == 3);
    CHECK(synapses(s).size() == 1);

    s.press(ImGuiKey_Z, {ImGuiMod_Ctrl});
    CHECK(s.state.circuit.neurons.size() == 2);
    s.press(ImGuiKey_Z, {ImGuiMod_Ctrl, ImGuiMod_Shift});
    CHECK(s.state.circuit.neurons.size() == 3);
}

TEST_CASE("dragging from the border creates a synapse") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{3, 0}));
    s.drag(s.border({0, 0}), s.at(Hex{3, 0}));
    CHECK(synapses(s) == std::vector<Synapse>{{1, 2, 1, 1}});
    s.hold(ImGuiMod_Alt, true);
    s.drag(s.border({3, 0}, 3), s.at(Hex{0, 0}));
    s.hold(ImGuiMod_Alt, false);
    CHECK(synapses(s) == std::vector<Synapse>{{1, 2, 1, 1}, {2, 1, -1, 1}});

    // A small movement on the border is not a loop; leaving and coming back is.
    s.drag(s.border({0, 0}, 4), s.border({0, 0}, 5));
    CHECK(synapses(s).size() == 2);
    s.moveTo(s.border({0, 0}, 4));
    s.button(true);
    s.moveTo(s.at(Hex{0, -1}));
    s.moveTo(s.at(Hex{0, 0}));
    s.button(false);
    s.rest();
    REQUIRE(synapses(s).size() == 3);
    CHECK(synapses(s)[2] == Synapse{1, 1, 1, 1});

    s.drag(s.border({0, 0}, 1), s.at(Hex{0, 3}));  // released on nothing
    CHECK(synapses(s).size() == 3);
}

TEST_CASE("dragging the body moves the selection, in one undo") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{3, 0}));
    CHECK(s.state.selection == Selection{{2}, {}});
    s.drag(s.at(Hex{0, 0}), s.at(Hex{2, 0}));  // not selected: selects and moves it
    CHECK(s.state.selection == Selection{{1}, {}});
    CHECK(s.state.circuit.neurons[0].position == Hex{2, 0});
    CHECK(synapses(s) == std::vector<Synapse>{{1, 2, 1, 1}});
    s.press(ImGuiKey_Z, {ImGuiMod_Ctrl});
    CHECK(s.state.circuit.neurons[0].position == Hex{0, 0});
    CHECK(synapses(s).empty());

    s.drag(s.at(Hex{0, 0}), s.at(Hex{3, 0}));  // occupied
    CHECK(s.state.circuit.neurons[0].position == Hex{0, 0});
    CHECK(s.state.message != "");

    s.drag(s.at(Point{-1, -1}), s.at(Point{4, 1}));
    CHECK(s.state.selection == Selection{{1, 2}, {}});
    s.drag(s.at(Hex{3, 0}), s.at(Hex{3, 2}));
    CHECK(s.state.circuit.neurons[0].position == Hex{0, 2});
    CHECK(s.state.circuit.neurons[1].position == Hex{3, 2});
}

TEST_CASE("clicking selects, R reverses, Delete deletes") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{1, 0}));
    s.click(s.at(Point{0.5, 0}));
    s.rest();
    CHECK(s.state.selection == Selection{{}, {{1, 2}}});
    s.press(ImGuiKey_R);
    CHECK(synapses(s) == std::vector<Synapse>{{2, 1, 1, 1}});
    CHECK(s.state.selection == Selection{{}, {{2, 1}}});
    s.hold(ImGuiMod_Shift, true);
    s.click(s.at(Hex{0, 0}));
    s.hold(ImGuiMod_Shift, false);
    s.rest();
    CHECK(s.state.selection == Selection{{1}, {{2, 1}}});
    s.click(s.at(Hex{0, 3}));
    s.rest();
    CHECK(s.state.selection.empty());
    s.click(s.at(Hex{1, 0}));
    s.press(ImGuiKey_Delete);
    CHECK(s.state.circuit.neurons.size() == 1);
    CHECK(synapses(s).empty());
}

TEST_CASE("the inspector: one confirmed value is one undo, and typing is not a shortcut") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.setField(115, "sr");  // S and R are letters here
    CHECK(s.state.circuit.neurons[0].label == "sr");
    s.setField(155, "12");
    CHECK(s.state.circuit.neurons[0].threshold == 12);
    s.press(ImGuiKey_Z, {ImGuiMod_Ctrl});
    CHECK(s.state.circuit.neurons[0].threshold == 1);
    CHECK(s.state.circuit.neurons[0].label == "sr");
    s.setField(155, "x");
    CHECK(s.state.message == "Soglia: serve un numero intero");
    CHECK(s.state.circuit.neurons[0].threshold == 1);

    // Leaving the field with a click on the canvas confirms, for the old selection.
    s.doubleClick(s.at(Hex{3, 0}));
    s.click({1500, 155});
    s.press(ImGuiKey_A, {ImGuiMod_Ctrl});
    s.type("7");
    s.click(s.at(Hex{0, 0}));
    s.rest();
    CHECK(s.state.circuit.neurons[1].threshold == 7);
    CHECK(s.state.circuit.neurons[0].threshold == 1);
    CHECK(s.state.selection == Selection{{1}, {}});
}

TEST_CASE("S sends an impulse") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.press(ImGuiKey_S);
    update(s.state, StepOnce{});
    CHECK(s.state.session.simulator().spikes().size() == 1);
    CHECK_FALSE(s.state.dialog);
    s.press(ImGuiKey_S, {ImGuiMod_Ctrl});
    CHECK(s.state.dialog == FileDialog::Save);
}

TEST_CASE("the question about unsaved changes") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.press(ImGuiKey_N, {ImGuiMod_Ctrl});
    REQUIRE(s.state.leaving);
    s.frames(3);
    s.press(ImGuiKey_Delete);  // the canvas does not listen meanwhile
    CHECK(s.state.circuit.neurons.size() == 1);
    s.press(ImGuiKey_Escape);
    s.frames(3);
    CHECK_FALSE(s.state.leaving);
    CHECK(s.state.circuit.neurons.size() == 1);
    s.press(ImGuiKey_Delete);
    CHECK(s.state.circuit.neurons.empty());
}

TEST_CASE("clicking a step of the raster goes there; the wheel looks back") {
    Screen s;
    const std::filesystem::path root = HEXAXON_SOURCE_DIR;
    update(s.state, OpenFile{root / "examples/detector.hxn"});
    s.frames(2);
    for (int i = 0; i < 32; ++i) update(s.state, StepOnce{});
    s.frames(2);
    s.click(s.cell(11, 2));
    s.rest();
    CHECK(s.state.session.lastStep() == 11);
    CHECK(s.state.session.known() == 32);
    s.click(s.cell(20, 0));  // forward again
    s.rest();
    CHECK(s.state.session.lastStep() == 20);
    s.click(s.cell(40, 0));  // not simulated yet
    s.rest();
    CHECK(s.state.session.lastStep() == 20);
    CHECK(s.state.circuit.neurons.size() == 8);

    // 46 columns: after 200 steps the view shows 154-199; five notches back, 139.
    for (int i = 0; i < 200; ++i) update(s.state, StepOnce{});
    s.frames(2);
    const std::int64_t end = s.state.session.known();
    s.moveTo(s.cell(0, 0));
    ImGui::GetIO().AddMouseWheelEvent(0, 5);
    s.frames(2);
    s.click(s.cell(0, 0));
    s.rest();
    CHECK(s.state.session.lastStep() == end - 46 - 15);
}

TEST_CASE("the raster scrolls to the row of the selected neuron, then leaves the user free") {
    Screen s;
    const std::filesystem::path root = HEXAXON_SOURCE_DIR;
    update(s.state, OpenFile{root / "examples/rule110.hxn"});
    s.frames(2);
    CHECK(s.rasterRow() == 0);
    const auto shown = observed(s.state);
    const std::int32_t index = shown.back();
    update(s.state, SelectNeuron{s.state.circuit.neurons[static_cast<std::size_t>(index)].id, false});
    s.frames(2);
    CHECK(s.rasterRow() > 0);
    CHECK(s.rasterRow() < static_cast<int>(shown.size()));
    const int there = s.rasterRow();
    s.moveTo(s.cell(3, 1));
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Shift, true);
    ImGui::GetIO().AddMouseWheelEvent(0, 2);
    s.frames(3);
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Shift, false);
    s.frames(2);
    CHECK(s.rasterRow() == there - 2);
}
