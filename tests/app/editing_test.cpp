// Whole gestures, as sequences of actions.
#include <filesystem>

#include <doctest/doctest.h>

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

std::vector<std::vector<std::int32_t>> raster(const Circuit& circuit) {
    Simulator simulator(compile(circuit));
    std::vector<std::vector<std::int32_t>> rows;
    for (int t = 0; t < 64; ++t) {
        simulator.step();
        rows.push_back(simulator.spikes());
    }
    return rows;
}

}  // namespace

TEST_CASE("a gesture and its contacts are one undo") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{1, 0}, true});
    REQUIRE(state.circuit.synapses == std::vector<Synapse>{{1, 2, 1, 1}});
    CHECK(state.selection == Selection{{2}, {}});
    CHECK(state.modified);

    send(state, Undo{});
    CHECK(state.circuit.neurons.size() == 1);
    CHECK(state.circuit.synapses.empty());
    CHECK(state.selection.empty());
    send(state, Redo{});
    CHECK(state.circuit.synapses.size() == 1);
    send(state, Undo{}, Undo{});
    CHECK(state.circuit == Circuit{});
    CHECK_FALSE(state.modified);
    send(state, Undo{});  // nothing left: no effect
    CHECK(state.circuit == Circuit{});
}

TEST_CASE("ids are never reused") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, DeleteSelection{}, AddNeuron{{0, 0}, true}, Undo{},
         AddNeuron{{0, 0}, true});
    CHECK(state.circuit.neurons.front().id == 3);
}

TEST_CASE("invalid edits change nothing and explain why") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{1, 0}, true}, AddNeuron{{5, 0}, true});
    const Circuit before = state.circuit;
    const auto rejected = [&](const Action& action) {
        update(state, action);
        CHECK(state.message != "");
        CHECK(state.circuit == before);
    };
    rejected(AddNeuron{{1, 0}, true});
    rejected(AddSynapse{1, 99, 1});
    send(state, SelectNeuron{1, false});
    CHECK(state.message == "");
    rejected(MoveSelection{{1, 0}, true});
    rejected(SetThreshold{0});
    rejected(SetLeak{1});
    rejected(SetStimulus{{-1}});
    send(state, SelectSynapse{{1, 2}, false});
    rejected(SetWeight{0});
    rejected(SetDelay{1001});

    // R does nothing if the opposite synapse exists, with the same delay...
    send(state, AddSynapse{2, 1, -1});
    const Circuit both = state.circuit;
    send(state, SelectSynapse{{1, 2}, false}, ReverseSelection{});
    CHECK(state.message != "");
    CHECK(state.circuit == both);
    CHECK(state.selection == Selection{{}, {{1, 2}}});
    // ... unless both are reversed.
    send(state, SelectSynapse{{2, 1}, true}, ReverseSelection{});
    CHECK(state.message == "");
    CHECK(state.circuit.synapses == std::vector<Synapse>{{2, 1, 1, 1}, {1, 2, -1, 1}});
}

TEST_CASE("synapses between the same neurons are told apart by their delay") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{1, 0}, true}, SelectSynapse{{1, 2, 1}, false},
         SetDelay{2});
    CHECK(state.selection == Selection{{}, {{1, 2, 2}}});  // it follows the delay
    send(state, AddSynapse{1, 2, -1});
    REQUIRE(state.circuit.synapses == std::vector<Synapse>{{1, 2, 1, 2}, {1, 2, -1, 1}});
    CHECK(state.selection == Selection{{}, {{1, 2, 1}}});

    // Only the selected one changes.
    send(state, SetWeight{-5});
    CHECK(state.circuit.synapses == std::vector<Synapse>{{1, 2, 1, 2}, {1, 2, -5, 1}});

    // A delay already taken is refused, with a warning, for one or for both.
    const Circuit before = state.circuit;
    send(state, SetDelay{2});
    CHECK(state.message == "sinapsi 1 → 2: ne esiste già una con ritardo 2");
    CHECK(state.circuit == before);
    CHECK(state.selection == Selection{{}, {{1, 2, 1}}});
    send(state, SelectParallel{1, 2, false});
    CHECK(state.selection == Selection{{}, {{1, 2, 1}, {1, 2, 2}}});
    send(state, SetDelay{7});
    CHECK(state.message == "sinapsi 1 → 2: ne esiste già una con ritardo 7");
    CHECK(state.circuit == before);

    // Shift adds those missing, then removes them all.
    send(state, SelectNeuron{1, false}, SelectSynapse{{1, 2, 2}, true}, SelectParallel{1, 2, true});
    CHECK(state.selection == Selection{{1}, {{1, 2, 1}, {1, 2, 2}}});
    send(state, SelectParallel{1, 2, true});
    CHECK(state.selection == Selection{{1}, {}});

    // R and Delete act on one of them.
    send(state, SelectSynapse{{1, 2, 2}, false}, ReverseSelection{});
    CHECK(state.circuit.synapses == std::vector<Synapse>{{2, 1, 1, 2}, {1, 2, -5, 1}});
    CHECK(state.selection == Selection{{}, {{2, 1, 2}}});
    send(state, DeleteSelection{});
    CHECK(state.circuit.synapses == std::vector<Synapse>{{1, 2, -5, 1}});
}

TEST_CASE("a new synapse takes the first free delay") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{1, 0}, true});  // the contact has delay 1
    send(state, AddSynapse{1, 2, -1});
    CHECK(state.selection == Selection{{}, {{1, 2, 2}}});
    send(state, SetDelay{4}, AddSynapse{1, 2, 1}, AddSynapse{1, 2, 1}, AddSynapse{1, 2, 1});
    CHECK(state.circuit.synapses ==
          std::vector<Synapse>{{1, 2, 1, 1}, {1, 2, -1, 4}, {1, 2, 1, 2}, {1, 2, 1, 3}, {1, 2, 1, 5}});
    send(state, AddSynapse{2, 1, 1}, AddSynapse{1, 1, 1});  // other ends, other delays
    CHECK(state.selection == Selection{{}, {{1, 1, 1}}});
    CHECK(state.circuit.synapses[5] == Synapse{2, 1, 1, 1});

    Circuit full = state.circuit;
    full.synapses.clear();
    for (std::int32_t delay = 1; delay <= kMaxDelay; ++delay) full.synapses.push_back({1, 2, 1, delay});
    state.circuit = full;
    send(state, AddSynapse{1, 2, 1});
    CHECK(state.message != "");
    CHECK(state.circuit == full);
}

TEST_CASE("selection") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{1, 0}, true}, AddNeuron{{5, 0}, true});
    send(state, SelectNeuron{1, false}, SelectNeuron{3, true}, SelectSynapse{{1, 2}, true});
    CHECK(state.selection == Selection{{1, 3}, {{1, 2}}});
    send(state, SelectNeuron{1, true});
    CHECK(state.selection == Selection{{3}, {{1, 2}}});
    send(state, SelectNeuron{2, false});
    CHECK(state.selection == Selection{{2}, {}});
    send(state, SelectArea{{-0.5, -0.5}, {1.5, 0.5}, false});
    CHECK(state.selection == Selection{{1, 2}, {}});
    send(state, SelectArea{{4, -1}, {6, 1}, true});
    CHECK(state.selection == Selection{{1, 2, 3}, {}});
    send(state, SelectNeuron{42, false});
    CHECK(state.selection.empty());
    send(state, SelectNeuron{1, false}, ClearSelection{});
    CHECK(state.selection.empty());
}

TEST_CASE("the selection goes round all the elements, in the order of the circuit") {
    AppState state;
    constexpr Point kCanvas{800, 600};
    const SelectNext next{true, kCanvas};
    const SelectNext previous{false, kCanvas};
    send(state, next);
    CHECK(state.selection.empty());

    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{1, 0}, true}, AddNeuron{{3, 0}, true},
         AddSynapse{3, 1, 1}, AddSynapse{3, 1, 1});
    send(state, ClearSelection{}, next);
    CHECK(state.selection.empty());  // there is nowhere to start from

    const std::vector<Selection> order = {{{1}, {}}, {{2}, {}}, {{3}, {}},
                                          {{}, {{1, 2, 1}}}, {{}, {{3, 1, 1}}}, {{}, {{3, 1, 2}}}};
    const Circuit before = state.circuit;
    send(state, SelectNeuron{1, false});
    for (std::size_t k = 1; k <= order.size(); ++k) {
        send(state, next);
        CHECK(state.selection == order[k % order.size()]);
    }
    for (std::size_t k = order.size(); k-- > 0;) {
        send(state, previous);
        CHECK(state.selection == order[k]);
    }
    CHECK(state.circuit == before);

    send(state, SelectNeuron{2, true}, next);  // two elements: no single place
    CHECK(state.selection == Selection{{1, 2}, {}});
}

TEST_CASE("the camera follows the selection only when it leaves the canvas") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{2, 0}, true}, AddNeuron{{50, 0}, true},
         AddSynapse{1, 3, 1}, SelectNeuron{1, false});
    const Camera before = state.camera;
    const SelectNext next{true, {800, 600}};
    send(state, next);
    CHECK(state.camera == before);
    send(state, next);
    CHECK(state.camera.center == toPlane(Hex{50, 0}));
    CHECK(state.camera.scale == before.scale);
    CHECK_FALSE(state.autoFit);
    send(state, next);  // a synapse: its middle
    CHECK(state.camera.center == toPlane(Hex{25, 0}));
}

TEST_CASE("the inspector changes every selected element in one undo") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{1, 0}, true}, AddNeuron{{2, 0}, true});
    send(state, SelectArea{{-1, -1}, {3, 1}, false}, SetThreshold{5}, SetLeak{4}, SetRefractory{2},
         SetLabel{"x"}, SetStimulus{{0, 3}});
    for (const Neuron& n : state.circuit.neurons) {
        CHECK(n.threshold == 5);
        CHECK(n.leak == 4);
        CHECK(n.refractory == 2);
        CHECK(n.label == "x");
        CHECK(n.stimulus == std::vector<std::int32_t>{0, 3});
    }
    send(state, SetThreshold{3});  // the leak follows the threshold
    for (const Neuron& n : state.circuit.neurons) CHECK(n.leak == 2);
    send(state, Undo{});
    for (const Neuron& n : state.circuit.neurons) CHECK(n.leak == 4);

    send(state, SelectSynapse{{1, 2}, false}, SelectSynapse{{2, 3}, true}, SetWeight{-7}, SetDelay{9});
    CHECK(state.circuit.synapses == std::vector<Synapse>{{1, 2, -7, 9}, {2, 3, -7, 9}});
}

TEST_CASE("only changes to the computation restart the simulation") {
    AppState state;
    send(state, OpenFile{kRoot / "examples/ring.hxn"}, StepOnce{}, StepOnce{}, StepOnce{});
    send(state, SelectNeuron{1, false}, SetLabel{"start"}, MoveSelection{{-3, 0}, true});
    CHECK(state.message == "");
    CHECK(state.session.lastStep() == 2);
    send(state, SetThreshold{1});  // no change at all
    CHECK(state.session.lastStep() == 2);

    send(state, Run{}, SetThreshold{2});
    CHECK(state.session.lastStep() == -1);
    CHECK(state.running);
    send(state, Pause{}, StepOnce{}, Undo{});
    CHECK(state.session.lastStep() == -1);
    CHECK_FALSE(state.running);
}

TEST_CASE("a manual impulse lasts for the session only") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{4, 0}, true}, SelectNeuron{2, false});
    const Circuit before = state.circuit;
    send(state, StepOnce{}, PulseSelection{}, PulseSelection{}, StepOnce{});
    CHECK(state.session.simulator().spikes() == std::vector<std::int32_t>{1});
    send(state, StepOnce{});
    CHECK(state.session.simulator().spikes().empty());
    CHECK(state.circuit == before);
    send(state, PulseSelection{}, Reset{}, StepOnce{});
    CHECK(state.session.simulator().spikes().empty());
}

TEST_CASE("a manual impulse is known to be waiting until its step") {
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, AddNeuron{{4, 0}, true}, SelectNeuron{2, false});
    const auto waiting = [&] { return state.session.impulseWaiting(1); };
    CHECK_FALSE(waiting());
    send(state, PulseSelection{});
    CHECK(waiting());
    CHECK_FALSE(state.session.impulseWaiting(0));
    send(state, StepOnce{});
    CHECK_FALSE(waiting());

    send(state, StepOnce{}, PulseSelection{}, StepOnce{}, StepOnce{});  // at t = 2
    CHECK_FALSE(waiting());
    send(state, GoToStep{1});  // it will be repeated
    CHECK(waiting());
    send(state, GoToStep{0});
    CHECK_FALSE(waiting());

    send(state, PulseSelection{}, MoveSelection{{1, 0}, true});
    CHECK(waiting());  // only the drawing has changed
    send(state, SetThreshold{2});
    CHECK_FALSE(waiting());
    send(state, PulseSelection{}, Reset{});
    CHECK_FALSE(waiting());
}

TEST_CASE("saving") {
    const test::TemporaryFolder folder;
    AppState state;
    send(state, AddNeuron{{0, 0}, true}, Save{});
    CHECK(state.dialog == FileDialog::Save);  // no name yet
    CHECK(state.modified);
    send(state, CloseDialog{});
    CHECK_FALSE(state.dialog);
    CHECK(state.modified);

    send(state, SaveAs{}, SaveFile{folder.path / "a"});
    CHECK(state.message == "");
    CHECK_FALSE(state.dialog);
    CHECK_FALSE(state.modified);
    CHECK(state.path == folder.path / "a.hxn");
    CHECK(readHxn(state.path).circuit == state.circuit);

    send(state, AddNeuron{{1, 0}, true}, Save{});
    CHECK_FALSE(state.dialog);
    CHECK_FALSE(state.modified);
    CHECK(readHxn(state.path).circuit == state.circuit);
    send(state, Undo{});
    CHECK(state.modified);
    send(state, Redo{});
    CHECK_FALSE(state.modified);

    // Completing the extension must not replace a file nobody asked about.
    const Circuit onDisk = state.circuit;
    send(state, SelectNeuron{1, false}, DeleteSelection{}, SaveFile{folder.path / "a"});
    CHECK(state.message.starts_with("a.hxn esiste già"));
    CHECK(readHxn(folder.path / "a.hxn").circuit == onDisk);

    send(state, SaveFile{folder.path / "missing" / "b.hxn"});
    CHECK(state.message.starts_with("impossibile scrivere"));
    CHECK(state.modified);
    CHECK(state.path == folder.path / "a.hxn");
}

TEST_CASE("unsaved changes are never lost without asking") {
    const test::TemporaryFolder folder;
    AppState state;
    send(state, Leave{Leaving::Quit});
    CHECK(state.quit);  // nothing to save

    for (const Leaving how : {Leaving::New, Leaving::Open, Leaving::Quit}) {
        const auto left = [&](const AppState& s) {
            if (how == Leaving::New) return s.circuit == Circuit{};
            if (how == Leaving::Open) return s.dialog == FileDialog::Open;
            return s.quit;
        };
        AppState s;
        send(s, AddNeuron{{0, 0}, true}, Leave{how});
        CHECK(s.leaving == how);
        CHECK_FALSE(left(s));
        send(s, StayHere{});
        CHECK_FALSE(s.leaving);
        CHECK_FALSE(left(s));

        AppState discard = s;
        send(discard, Leave{how}, DiscardChanges{});
        CHECK(left(discard));
        CHECK_FALSE(discard.leaving);

        // Save, but cancel the dialog, then fail, then succeed.
        send(s, Leave{how}, Save{});
        CHECK(s.dialog == FileDialog::Save);
        send(s, CloseDialog{});
        CHECK(s.leaving == how);
        CHECK_FALSE(left(s));
        send(s, Save{}, SaveFile{folder.path / "missing" / "x.hxn"});
        CHECK(s.leaving == how);
        CHECK_FALSE(left(s));
        const auto path = folder.path / (std::to_string(static_cast<int>(how)) + ".hxn");
        send(s, Save{}, SaveFile{path});
        CHECK(left(s));
        CHECK_FALSE(s.leaving);
        CHECK(readHxn(path).circuit->neurons.size() == 1);
    }
}

TEST_CASE("a new circuit starts from scratch") {
    AppState state;
    send(state, OpenFile{kRoot / "examples/ring.hxn"}, SelectNeuron{1, false}, SetLabel{"x"},
         Leave{Leaving::New}, DiscardChanges{});
    CHECK(state.circuit == Circuit{});
    CHECK(state.path.empty());
    CHECK_FALSE(state.modified);
    CHECK_FALSE(state.history.canUndo());
    CHECK(state.session.simulator().network() == compile(Circuit{}));
}

TEST_CASE("generator, built from scratch, saved and opened again, runs like the example") {
    const test::TemporaryFolder folder;
    const Circuit example = *readHxn(kRoot / "examples/generator.hxn").circuit;
    AppState state;
    for (const Neuron& n : example.neurons) {
        send(state, AddNeuron{n.position, true}, SetLabel{n.label}, SetThreshold{n.threshold},
             SetStimulus{n.stimulus});
    }
    CHECK(state.circuit.synapses.empty());  // no neurons side by side
    for (const Synapse& s : example.synapses) {
        send(state, AddSynapse{s.from, s.to, s.weight > 0 ? 1 : -1}, SetWeight{s.weight}, SetDelay{s.delay});
    }
    CHECK(state.message == "");
    CHECK(state.circuit == example);
    send(state, SaveFile{folder.path / "generator.hxn"}, Leave{Leaving::New},
         OpenFile{folder.path / "generator.hxn"});
    CHECK(raster(state.circuit) == raster(example));
}

TEST_CASE("ring, built side by side, needs only some directions and signs corrected") {
    const Circuit example = *readHxn(kRoot / "examples/ring.hxn").circuit;
    AppState state;
    for (const Neuron& n : example.neurons) {
        send(state, AddNeuron{n.position, true}, SetLabel{n.label}, SetStimulus{n.stimulus});
    }
    REQUIRE(state.circuit.synapses.size() == example.synapses.size());
    for (const Synapse& wanted : example.synapses) {
        const SynapseKey ends{wanted.from, wanted.to};
        send(state, SelectSynapse{ends, false});
        if (state.selection.empty()) {
            send(state, SelectSynapse{{wanted.to, wanted.from}, false}, ReverseSelection{});
        }
        CHECK(state.selection == Selection{{}, {ends}});
        send(state, SetWeight{wanted.weight});
    }
    CHECK(compile(state.circuit) == compile(example));
}

TEST_CASE("opening a known file asks first about unsaved changes, without a dialog") {
    AppState state;
    const auto ring = kRoot / "examples/ring.hxn";
    send(state, AddNeuron{{0, 0}, true}, Leave{Leaving::Open, ring});
    CHECK(state.leaving == Leaving::Open);
    CHECK(state.circuit.neurons.size() == 1);
    send(state, StayHere{});
    CHECK(state.circuit.neurons.size() == 1);
    // The refused file is forgotten.
    send(state, Leave{Leaving::Open}, DiscardChanges{});
    CHECK(state.dialog == FileDialog::Open);
    send(state, CloseDialog{}, Leave{Leaving::Open, ring}, DiscardChanges{});
    CHECK_FALSE(state.dialog);
    CHECK(state.path == ring);
    CHECK(state.circuit.neurons.size() == 9);
    send(state, Leave{Leaving::Open, kRoot / "examples/fsm.hxn"});
    CHECK(state.path.filename() == "fsm.hxn");
}
