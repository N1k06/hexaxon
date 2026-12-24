// Copy, paste, duplicate, insert and search.
#include <doctest/doctest.h>

#include <fstream>

#include "app/state.h"
#include "core/hxn.h"
#include "temporary_folder.h"

using namespace hexaxon;

namespace {

const std::filesystem::path kRoot = HEXAXON_SOURCE_DIR;

template <typename... Actions>
void send(AppState& state, const Actions&... actions) {
    (update(state, actions), ...);
}

}  // namespace

TEST_CASE("a part has the synapses among its neurons only, and its fields") {
    Circuit c;
    c.neurons = {{.id = 4, .position = {5, 0}, .label = "a", .threshold = 3, .leak = 1, .stimulus = {2, 7}},
                 {.id = 6, .position = {9, 0}, .refractory = 2},
                 {.id = 8, .position = {9, 4}}};
    c.synapses = {{4, 6, -3, 5}, {4, 4, 1, 2}, {6, 8, 1, 1}};
    const Circuit part = partOf(c, {{4, 6}, {{6, 8}}});
    CHECK(part.neurons == std::vector{c.neurons[0], c.neurons[1]});
    CHECK(part.synapses == std::vector{c.synapses[0], c.synapses[1]});

    const Circuit placed = withPiece(c, centered(part), 20, {0, 0}, true);
    REQUIRE(placed.neurons.size() == 5);
    CHECK(placed.neurons[3] == Neuron{20, {-2, 0}, "a", 3, 0, 1, {2, 7}});
    CHECK(placed.neurons[4] == Neuron{21, {2, 0}, "", 1, 2, 0, {}});
    CHECK(placed.synapses.size() == 5);
    CHECK(placed.synapses[3] == Synapse{20, 21, -3, 5});
    CHECK(placed.synapses[4] == Synapse{20, 20, 1, 2});
}

TEST_CASE("placing connects the new neighbours, not those already side by side in the piece") {
    Circuit c;
    c.neurons = {{.id = 1, .position = {0, 0}}};
    Circuit piece;
    piece.neurons = {{.id = 1, .position = {0, 0}}, {.id = 2, .position = {1, 0}}};  // no synapse
    const Circuit connected = withPiece(c, piece, 2, {1, 0}, true);
    CHECK(connected.synapses == std::vector{Synapse{1, 2, 1, 1}});
    CHECK(withPiece(c, piece, 2, {1, 0}, false).synapses.empty());
}

TEST_CASE("paste, place, undo") {
    AppState state;
    send(state, OpenFile{kRoot / "examples/ring.hxn"});
    const Circuit ring = state.circuit;
    send(state, OpenFile{kRoot / "examples/fsm.hxn"}, Paste{formatHxn(ring)});
    REQUIRE(state.placing);
    CHECK_FALSE(state.modified);

    // On an occupied point nothing happens, and one can try elsewhere.
    const Circuit before = state.circuit;
    send(state, Place{before.neurons[0].position, true});
    CHECK(state.message != "");
    CHECK(state.circuit == before);
    REQUIRE(state.placing);
    send(state, Place{{30, 0}, true});
    CHECK(state.message == "");
    CHECK_FALSE(state.placing);
    CHECK(state.circuit.neurons.size() == before.neurons.size() + ring.neurons.size());
    CHECK(state.circuit.synapses.size() == before.synapses.size() + ring.synapses.size());
    CHECK(state.selection.neurons.size() == ring.neurons.size());
    CHECK_FALSE(state.selection.neurons.contains(1));
    CHECK(compile(partOf(state.circuit, state.selection)) == compile(ring));

    send(state, Undo{});
    CHECK(state.circuit == before);
    send(state, Place{{50, 0}, true});  // nothing left to place
    CHECK(state.circuit == before);
    // Ids are not reused, even after undo.
    send(state, AddNeuron{{50, 0}, true});
    CHECK(state.circuit.neurons.back().id == 6 + 9 + 1);
}

TEST_CASE("duplicate, cancel, and leaving the circuit") {
    AppState state;
    send(state, OpenFile{kRoot / "examples/ring.hxn"}, Duplicate{});
    CHECK_FALSE(state.placing);  // nothing selected
    send(state, SelectNeuron{1, false}, SelectNeuron{2, true}, Duplicate{});
    REQUIRE(state.placing);
    CHECK(state.placing->neurons.size() == 2);
    CHECK(state.placing->synapses.size() == 1);
    send(state, CancelPlacing{});
    CHECK_FALSE(state.placing);
    send(state, Duplicate{}, OpenFile{kRoot / "examples/fsm.hxn"});
    CHECK_FALSE(state.placing);
}

TEST_CASE("what cannot be pasted or inserted leaves a message") {
    const test::TemporaryFolder folder;
    AppState state;
    for (const char* text : {"", "ciao", "{\"format\": \"hexaxon\", \"version\": 1, \"neurons\": [], \"synapses\": []}"}) {
        send(state, Paste{text});
        CHECK(state.message == "niente da incollare: gli appunti non contengono neuroni");
        CHECK_FALSE(state.placing);
    }
    REQUIRE_FALSE(writeHxn(folder.path / "empty.hxn", Circuit{}));
    send(state, Insert{});
    CHECK(state.dialog == FileDialog::Insert);
    send(state, InsertFile{folder.path / "empty.hxn"});
    CHECK_FALSE(state.dialog);
    CHECK(state.message == "empty.hxn: non contiene neuroni");
    send(state, InsertFile{folder.path / "missing.hxn"});
    CHECK(state.message.starts_with("missing.hxn: impossibile leggere"));
    CHECK_FALSE(state.placing);

    // Too many for the ids left.
    Circuit last;
    last.neurons = {{.id = std::numeric_limits<std::int32_t>::max() - 1}};
    REQUIRE_FALSE(writeHxn(folder.path / "last.hxn", last));
    send(state, OpenFile{folder.path / "last.hxn"}, InsertFile{kRoot / "examples/ring.hxn"}, Place{{40, 0}, true});
    CHECK(state.message.starts_with("id esauriti"));
    CHECK(state.circuit == last);
}

TEST_CASE("inserting a file does not touch path, history or unsaved mark until it is placed") {
    AppState state;
    send(state, OpenFile{kRoot / "examples/fsm.hxn"}, InsertFile{kRoot / "examples/ring.hxn"});
    CHECK(state.path.filename() == "fsm.hxn");
    CHECK_FALSE(state.modified);
    CHECK_FALSE(state.history.canUndo());
    send(state, Place{{30, 0}, true});
    CHECK(state.path.filename() == "fsm.hxn");
    CHECK(state.modified);
}

TEST_CASE("search by label") {
    AppState state;
    send(state, OpenFile{kRoot / "examples/comparator.hxn"});
    const auto label = [&] {
        REQUIRE(state.selection.neurons.size() == 1);
        return std::ranges::find(state.circuit.neurons, *state.selection.neurons.begin(), &Neuron::id)->label;
    };
    send(state, FindNeuron{"MIN", false});
    CHECK(label() == "aMin");
    CHECK(state.camera.center == toPlane(Hex{7, 0}));
    CHECK_FALSE(state.autoFit);
    send(state, FindNeuron{"min", true});
    CHECK(label() == "bMin");
    send(state, FindNeuron{"min", true});
    CHECK(label() == "min");
    send(state, FindNeuron{"min", true});
    CHECK(label() == "aMin");  // round again
    send(state, FindNeuron{"xyz", true});
    CHECK(state.message == "nessuna etichetta contiene \"xyz\"");
    CHECK(label() == "aMin");
    send(state, FindNeuron{"", false});
    CHECK(label() == "aMin");

    state.circuit.neurons[0].label = "Però È";
    send(state, FindNeuron{"PERÒ è", false});
    CHECK(label() == "Però È");
}
