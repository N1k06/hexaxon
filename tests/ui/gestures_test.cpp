// The whole interface, driven by mouse and keyboard events. ImGui runs without
// a window: nothing is shown and no GPU is needed.
#include <cmath>

#include <doctest/doctest.h>
#include <imgui.h>

#include "core/hxn.h"
#include "ui/panels.h"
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

    int rasterRow() const { return ui_.rasterRow; }
    std::string mode() const { return currentMode(state, ui_).name; }

    // Whether the last frame drew the outline of a neuron ready to be connected.
    bool highlights(Hex h, ImU32 color = color::kExcites) const {
        const ImVec2 corner = at(hexagon(toPlane(h), kApothem)[0]);
        for (const ImDrawList* list : ImGui::GetDrawData()->CmdLists) {
            for (const ImDrawVert& v : list->VtxBuffer) {
                if (v.col == color && std::hypot(v.pos.x - corner.x, v.pos.y - corner.y) < 4) return true;
            }
        }
        return false;
    }

    // Whether the last frame drew the ring of an impulse that is waiting.
    bool showsRing(Hex h, ImU32 color = color::kFired) const {
        const ImVec2 corner = at(hexagon(toPlane(h), kRingApothem)[0]);
        for (const ImDrawList* list : ImGui::GetDrawData()->CmdLists) {
            for (const ImDrawVert& v : list->VtxBuffer) {
                if (v.col == color && std::hypot(v.pos.x - corner.x, v.pos.y - corner.y) < 3) return true;
            }
        }
        return false;
    }

    // Whether the last frame drew a neuron there: looks for its top corner.
    bool showsNeuron(Hex h) const {
        const ImVec2 corner = at(hexagon(toPlane(h), kApothem)[0]);
        for (const ImDrawList* list : ImGui::GetDrawData()->CmdLists) {
            for (const ImDrawVert& v : list->VtxBuffer) {
                if (std::hypot(v.pos.x - corner.x, v.pos.y - corner.y) < 3) return true;
            }
        }
        return false;
    }

    // Middle of a cell of the raster.
    ImVec2 cell(int column, int row) const {
        return {104.0f + 24.5f * static_cast<float>(column), 772.0f + 27.0f * static_cast<float>(row)};
    }

    // Row of the inspector for neurons or for synapses.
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

TEST_CASE("in drawing mode a neuron follows the mouse and a click creates it") {
    Screen s;
    s.moveTo(s.at(Hex{0, 0}));
    CHECK_FALSE(s.showsNeuron({0, 0}));
    s.press(ImGuiKey_D);
    s.frames();
    CHECK(s.showsNeuron({0, 0}));
    s.moveTo(s.at(Point{1.2, 0.1}));  // snaps to the nearest point
    CHECK(s.showsNeuron({1, 0}));
    CHECK_FALSE(s.showsNeuron({0, 0}));
    CHECK(s.state.circuit.neurons.empty());

    s.click(s.at(Hex{0, 0}));
    s.click(s.at(Hex{0, 0}));  // quickly again: neither a second neuron nor a pulse
    s.rest();
    REQUIRE(s.state.circuit.neurons.size() == 1);
    update(s.state, StepOnce{});
    CHECK(s.state.session.sinceSpike()[0] != 0);

    s.click(s.at(Hex{1, 0}));
    CHECK(synapses(s) == std::vector<Synapse>{{1, 2, 1, 1}});
    s.hold(ImGuiMod_Ctrl, true);
    s.click(s.at(Hex{2, 0}));
    s.hold(ImGuiMod_Ctrl, false);
    CHECK(s.state.circuit.neurons.size() == 3);
    CHECK(synapses(s).size() == 1);

    // Everything else works as usual.
    s.rest();
    s.click(s.at(Hex{0, 0}));
    CHECK(s.state.selection == Selection{{1}, {}});
    s.drag(s.at(Point{-1, -1}), s.at(Point{4, 1}));
    CHECK(s.state.selection == Selection{{1, 2, 3}, {}});
    CHECK(s.state.circuit.neurons.size() == 3);

    s.moveTo(s.at(Hex{0, 2}));
    CHECK(s.showsNeuron({0, 2}));
    s.press(ImGuiKey_Escape);
    s.frames();
    CHECK_FALSE(s.showsNeuron({0, 2}));
    s.click(s.at(Hex{0, 2}));
    CHECK(s.state.circuit.neurons.size() == 3);
    CHECK(s.state.selection == Selection{});
}

TEST_CASE("in drawing mode a free point under a curve can be filled") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{4, 0}));
    s.drag(s.border({0, 0}), s.at(Hex{4, 0}));
    REQUIRE(synapses(s).size() == 1);
    s.press(ImGuiKey_D);
    s.click(s.at(Hex{2, 0}));
    CHECK(s.state.circuit.neurons.size() == 3);
}

TEST_CASE("the canvas tells the current mode") {
    Screen s;
    CHECK(s.mode() == "Selezione");
    s.press(ImGuiKey_D);
    CHECK(s.mode() == "Disegna");
    s.click(s.at(Hex{0, 0}));
    s.press(ImGuiKey_D, {ImGuiMod_Ctrl});
    CHECK(s.mode() == "Posa");
    s.press(ImGuiKey_Escape);  // only drops the copy
    CHECK(s.mode() == "Disegna");
    s.press(ImGuiKey_Escape);
    CHECK(s.mode() == "Selezione");
}

TEST_CASE("the toolbar button turns drawing mode on and off") {
    Screen s;
    s.click({1210, 24});
    s.rest();
    s.click(s.at(Hex{0, 0}));
    CHECK(s.state.circuit.neurons.size() == 1);
    s.click({1210, 24});
    s.rest();
    s.click(s.at(Hex{0, 2}));
    CHECK(s.state.circuit.neurons.size() == 1);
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

TEST_CASE("the border is wide, reaches outside and lights up") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{3, 0}));
    s.moveTo(s.at(Hex{0, 0}));
    CHECK_FALSE(s.highlights({0, 0}));
    for (const double x : {0.2, 0.33, 0.41}) {
        CAPTURE(x);
        s.moveTo(s.at(Point{x, 0}));
        CHECK(s.highlights({0, 0}));
        CHECK_FALSE(s.highlights({3, 0}));
    }
    s.hold(ImGuiMod_Alt, true);  // it would inhibit
    s.frames();
    CHECK(s.highlights({0, 0}, color::kInhibits));
    s.hold(ImGuiMod_Alt, false);
    s.moveTo(s.at(Point{0.47, 0}));
    CHECK_FALSE(s.highlights({0, 0}));

    s.drag(s.at(Point{0.2, 0}), s.at(Point{2.6, 0}));  // both ends off the hexagon's edge
    CHECK(synapses(s) == std::vector<Synapse>{{1, 2, 1, 1}});
    s.drag(s.at(Point{3.41, 0}), s.at(Point{0, 0.41}));
    CHECK(synapses(s) == std::vector<Synapse>{{1, 2, 1, 1}, {2, 1, 1, 1}});

    // Synapses come before the part outside: they stay easy to select.
    s.click(s.at(Point{0.41, 0.09}));
    CHECK(s.state.selection == Selection{{}, {{1, 2}}});
    // But not while connecting: the neuron is what matters.
    s.doubleClick(s.at(Hex{0, 2}));
    s.drag(s.border({0, 2}), s.at(Point{0.41, 0.09}));
    CHECK(synapses(s).back() == Synapse{3, 1, 1, 1});
}

TEST_CASE("double click on a neuron sends it an impulse") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{3, 0}));
    const Circuit before = s.state.circuit;
    s.doubleClick(s.at(Hex{0, 0}));
    CHECK(s.state.circuit == before);
    CHECK(s.state.selection == Selection{{1}, {}});
    update(s.state, StepOnce{});
    CHECK(s.state.session.simulator().spikes() == std::vector<std::int32_t>{0});

    s.doubleClick(s.border({3, 0}));  // the border is part of the neuron
    update(s.state, StepOnce{});
    CHECK(s.state.session.simulator().spikes() == std::vector<std::int32_t>{1});
    update(s.state, StepOnce{});
    CHECK(s.state.session.simulator().spikes().empty());
}

TEST_CASE("a dragged neuron leaves its place at once, and never flashes back") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{3, 0}));
    REQUIRE(s.showsNeuron({0, 0}));
    s.moveTo(s.at(Hex{0, 0}));
    s.button(true);
    s.moveTo(s.at(Hex{0, 1}));  // neuron 2 was selected: it stays
    CHECK(s.showsNeuron({0, 1}));
    CHECK(s.showsNeuron({3, 0}));
    s.moveTo(s.at(Hex{0, 2}));
    CHECK(s.showsNeuron({0, 2}));
    CHECK_FALSE(s.showsNeuron({0, 0}));
    CHECK(s.state.circuit.neurons[0].position == Hex{0, 0});  // until the release

    ImGui::GetIO().AddMouseButtonEvent(0, false);
    for (int i = 0; i < 3; ++i) {
        s.frames();
        CHECK(s.showsNeuron({0, 2}));
        CHECK_FALSE(s.showsNeuron({0, 0}));
    }
    CHECK(s.state.circuit.neurons[0].position == Hex{0, 2});

    // An occupied place: it goes back.
    s.rest();
    s.drag(s.at(Hex{0, 2}), s.at(Hex{3, 0}));
    CHECK(s.showsNeuron({0, 2}));
    CHECK(s.state.circuit.neurons[0].position == Hex{0, 2});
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

TEST_CASE("bridges side by side are selected one at a time, a merged one as a whole") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{1, 0}));
    s.state.circuit.synapses = {{1, 2, 1, 1}, {1, 2, -4, 2}};
    ++s.state.revision;
    s.frames(2);
    s.click(s.at(Point{0.5, kLaneOffset}));
    s.rest();
    CHECK(s.state.selection == Selection{{}, {{1, 2, 2}}});
    s.click(s.at(Point{0.5, -kLaneOffset}));
    s.rest();
    CHECK(s.state.selection == Selection{{}, {{1, 2, 1}}});

    s.state.circuit.synapses.push_back({1, 2, 1, 3});
    ++s.state.revision;
    s.frames(2);
    s.click(s.at(Point{0.5, 0}));
    s.rest();
    const Selection all{{}, {{1, 2, 1}, {1, 2, 2}, {1, 2, 3}}};
    CHECK(s.state.selection == all);

    // The inspector lists them; a click on a row leaves only that one.
    std::set<std::int32_t> found;
    for (float y = 250; y < 500; y += 12) {
        s.click(s.at(Point{0.5, 0}));
        s.rest();
        REQUIRE(s.state.selection == all);
        s.click({1500, y});
        s.press(ImGuiKey_Escape);
        s.rest();
        if (s.state.selection.synapses.size() == 1) found.insert(s.state.selection.synapses.begin()->delay);
    }
    CHECK(found == std::set<std::int32_t>{1, 2, 3});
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

TEST_CASE("a neuron shows the impulse it is waiting for") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{3, 0}));
    CHECK_FALSE(s.showsRing({0, 0}));
    s.doubleClick(s.at(Hex{0, 0}));
    CHECK(s.showsRing({0, 0}));
    CHECK_FALSE(s.showsRing({3, 0}));
    update(s.state, StepOnce{});
    s.frames();
    CHECK_FALSE(s.showsRing({0, 0}));
    s.press(ImGuiKey_S);  // the neuron is lit: the ring must stand out
    CHECK(s.showsRing({0, 0}, color::kDarkText));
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

TEST_CASE("the arrows select the next and the previous element, but not while typing") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    s.doubleClick(s.at(Hex{3, 0}));
    s.click(s.at(Hex{0, 0}));
    s.rest();
    s.press(ImGuiKey_RightArrow);
    CHECK(s.state.selection == Selection{{2}, {}});
    s.press(ImGuiKey_LeftArrow);
    CHECK(s.state.selection == Selection{{1}, {}});
    s.press(ImGuiKey_RightArrow, {ImGuiMod_Ctrl});
    CHECK(s.state.selection == Selection{{1}, {}});

    s.click({1500, 115});  // the label
    REQUIRE(ImGui::GetIO().WantTextInput);
    s.press(ImGuiKey_RightArrow);
    CHECK(s.state.selection == Selection{{1}, {}});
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

TEST_CASE("copy, open another file, paste under the cursor") {
    Screen s;
    const std::filesystem::path root = HEXAXON_SOURCE_DIR;
    update(s.state, OpenFile{root / "examples/ring.hxn"});
    update(s.state, SelectArea{{-10, -10}, {10, 10}, false});
    s.frames(2);
    s.press(ImGuiKey_C, {ImGuiMod_Ctrl});
    update(s.state, Leave{Leaving::New});
    s.frames(2);
    s.press(ImGuiKey_V, {ImGuiMod_Ctrl});
    REQUIRE(s.state.placing);
    s.moveTo(s.at(Hex{1, 1}));
    s.frames(2);
    CHECK(s.state.circuit.neurons.empty());
    s.click(s.at(Hex{1, 1}));
    s.rest();
    CHECK_FALSE(s.state.placing);
    REQUIRE(s.state.circuit.neurons.size() == 9);
    CHECK(s.state.selection.neurons.size() == 9);
    // "clear", in the middle of the ring, is where the mouse was.
    const auto clear = std::ranges::find(s.state.circuit.neurons, std::string("clear"), &Neuron::label);
    CHECK(clear->position == Hex{1, 1});
    CHECK(s.state.circuit.synapses.size() == 14);
    CHECK(s.state.circuit == partOf(s.state.circuit, s.state.selection));
}

TEST_CASE("a duplicate connects to its new neighbours, not with Ctrl; Esc drops it") {
    Screen s;
    s.doubleClick(s.at(Hex{0, 0}));
    REQUIRE(s.state.circuit.neurons.size() == 1);
    s.press(ImGuiKey_D, {ImGuiMod_Ctrl});
    REQUIRE(s.state.placing);
    s.press(ImGuiKey_Escape);
    CHECK_FALSE(s.state.placing);

    s.press(ImGuiKey_D, {ImGuiMod_Ctrl});
    s.click(s.at(Hex{1, 0}));
    s.rest();
    CHECK(s.state.circuit.neurons.size() == 2);
    CHECK(synapses(s) == std::vector{Synapse{1, 2, 1, 1}});

    s.press(ImGuiKey_D, {ImGuiMod_Ctrl});
    s.hold(ImGuiMod_Ctrl, true);
    s.click(s.at(Hex{2, 0}));
    s.hold(ImGuiMod_Ctrl, false);
    s.rest();
    CHECK(s.state.circuit.neurons.size() == 3);
    CHECK(synapses(s).size() == 1);

    // On an occupied point it keeps following the cursor.
    s.press(ImGuiKey_D, {ImGuiMod_Ctrl});
    s.click(s.at(Hex{0, 0}));
    s.rest();
    CHECK(s.state.circuit.neurons.size() == 3);
    CHECK(s.state.placing);
}

TEST_CASE("searching while typing, Enter for the next one, Esc to close") {
    Screen s;
    const std::filesystem::path root = HEXAXON_SOURCE_DIR;
    update(s.state, OpenFile{root / "examples/comparator.hxn"});
    s.frames(2);
    const auto selected = [&] {
        REQUIRE(s.state.selection.neurons.size() == 1);
        return std::ranges::find(s.state.circuit.neurons, *s.state.selection.neurons.begin(), &Neuron::id)->label;
    };
    s.press(ImGuiKey_F, {ImGuiMod_Ctrl});
    s.frames(2);
    s.type("MIN");
    CHECK(selected() == "aMin");
    s.press(ImGuiKey_Enter);
    s.frames(3);
    CHECK(selected() == "bMin");
    s.press(ImGuiKey_Enter);
    s.frames(3);
    CHECK(selected() == "min");
    // Clicks on the field do not reach the canvas under it.
    s.click({1100, 115});
    s.rest();
    CHECK(selected() == "min");
    s.press(ImGuiKey_Escape);
    s.frames(3);
    CHECK_FALSE(ImGui::GetIO().WantTextInput);
    const std::size_t count = s.state.circuit.neurons.size();
    s.press(ImGuiKey_Delete);  // shortcuts work again
    CHECK(s.state.circuit.neurons.size() == count - 1);
}
