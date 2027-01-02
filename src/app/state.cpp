#include "app/state.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <system_error>
#include <type_traits>
#include <utility>

#include "core/hxn.h"

namespace hexaxon {

namespace {

constexpr auto kFrameBudget = std::chrono::milliseconds(8);
using Clock = std::chrono::steady_clock;

// Works towards the requested step for at most one frame.
void seek(Session& session) {
    const auto deadline = Clock::now() + kFrameBudget;
    while (session.seeking() && Clock::now() < deadline) session.step();
}

void pause(AppState& state) {
    state.running = false;
    state.pendingSteps = 0;
}

// Restarts from before t = 0; keeps running if it was.
void rewind(AppState& state, Network network) {
    state.pendingSteps = 0;
    state.session = Session(std::move(network));
}

// Puts another version of the circuit in place. The simulation goes on if the
// change does not touch the computation.
void replaceCircuit(AppState& state, Circuit circuit) {
    state.circuit = std::move(circuit);
    ++state.revision;
    state.modified = state.circuit != state.saved;
    state.selection = restricted(state.selection, state.circuit);
    state.autoFit = false;
    Network network = compile(state.circuit);
    if (network != state.session.simulator().network()) rewind(state, std::move(network));
}

// One undoable change. Returns false, with a message, if the result is invalid.
bool change(AppState& state, Circuit circuit) {
    if (auto error = findError(circuit)) {
        state.message = *error;
        return false;
    }
    if (circuit == state.circuit) return true;
    state.history.record(state.circuit);
    replaceCircuit(state, std::move(circuit));
    return true;
}

// Starts working on another circuit.
void load(AppState& state, Circuit circuit, std::filesystem::path path) {
    state.saved = circuit;
    state.selection = {};
    state.history = {};
    state.placing.reset();
    state.path = std::move(path);
    state.nextId = 1;
    for (const Neuron& neuron : circuit.neurons) {
        // The largest id leaves no room: AddNeuron reports it.
        const bool last = neuron.id == std::numeric_limits<std::int32_t>::max();
        state.nextId = std::max(state.nextId, last ? neuron.id : neuron.id + 1);
    }
    replaceCircuit(state, std::move(circuit));
    pause(state);
    rewind(state, compile(state.circuit));
    state.autoFit = true;
    state.fittedSize = {};
}

void open(AppState& state, const std::filesystem::path& path) {
    ReadResult file = readHxn(path);
    if (!file.circuit) {
        state.message = path.filename().string() + ": " + file.error;
        return;
    }
    load(state, std::move(*file.circuit), path);
}

void leave(AppState& state, Leaving how) {
    state.leaving.reset();
    switch (how) {
        case Leaving::New: load(state, {}, {}); break;
        case Leaving::Open:
            if (state.opening.empty()) {
                state.dialog = FileDialog::Open;
            } else {
                open(state, std::exchange(state.opening, {}));
            }
            break;
        case Leaving::Quit: state.quit = true; break;
    }
}

void write(AppState& state, const std::filesystem::path& path) {
    if (auto error = writeHxn(path, state.circuit)) {
        state.message = *error;
        return;
    }
    state.path = path;
    state.saved = state.circuit;
    state.modified = false;
    if (state.leaving) leave(state, *state.leaving);
}

template <typename Set>
void changeNeurons(AppState& state, Set set) {
    Circuit circuit = state.circuit;
    for (Neuron& neuron : circuit.neurons) {
        if (state.selection.neurons.contains(neuron.id)) set(neuron);
    }
    change(state, std::move(circuit));
}

template <typename Set>
void changeSynapses(AppState& state, Set set) {
    Circuit circuit = state.circuit;
    Selection selection{state.selection.neurons, {}};
    for (Synapse& synapse : circuit.synapses) {
        if (state.selection.synapses.contains(keyOf(synapse))) {
            set(synapse);
            selection.synapses.insert(keyOf(synapse));  // the delay may be another
        }
    }
    if (change(state, std::move(circuit))) state.selection = std::move(selection);
}

template <typename T>
void select(std::set<T>& selected, const T& element) {
    if (!selected.erase(element)) selected.insert(element);
}

// ---------------------------------------------------------------- files

void apply(AppState& state, const Leave& action) {
    state.opening = action.path;
    if (state.modified) {
        state.leaving = action.how;
    } else {
        leave(state, action.how);
    }
}

void apply(AppState& state, const DiscardChanges&) {
    if (state.leaving) leave(state, *state.leaving);
}

void apply(AppState& state, const StayHere&) { state.leaving.reset(); }

void apply(AppState& state, const Save&) {
    if (state.path.empty()) {
        state.dialog = FileDialog::Save;
    } else {
        write(state, state.path);
    }
}

void apply(AppState& state, const SaveAs&) { state.dialog = FileDialog::Save; }

void apply(AppState& state, const OpenFile& action) {
    state.dialog.reset();
    open(state, action.path);
}

void apply(AppState& state, const SaveFile& action) {
    state.dialog.reset();
    std::filesystem::path path = action.path;
    if (path.extension().empty()) {
        path += ".hxn";
        // The dialog asked about the name without extension, not about this one.
        std::error_code ignored;
        if (std::filesystem::exists(path, ignored)) {
            state.message = path.filename().string() + " esiste già: per sostituirlo sceglilo per intero";
            return;
        }
    }
    write(state, path);
}

void apply(AppState& state, const CloseDialog& action) {
    state.dialog.reset();
    state.message = action.error;
}

// ---------------------------------------------------------------- editing

void apply(AppState& state, const AddNeuron& action) {
    if (state.nextId == std::numeric_limits<std::int32_t>::max()) {
        state.message = "id esauriti: il circuito contiene già il più grande possibile";
        return;
    }
    const std::int32_t id = state.nextId;
    if (change(state, withNeuron(state.circuit, id, action.position, action.connect))) {
        ++state.nextId;
        state.selection = {{id}, {}};
    }
}

void apply(AppState& state, const AddSynapse& action) {
    Circuit circuit = state.circuit;
    std::set<std::int32_t> taken;
    for (const Synapse& s : circuit.synapses) {
        if (s.from == action.from && s.to == action.to) taken.insert(s.delay);
    }
    std::int32_t delay = 1;
    while (delay < kMaxDelay && taken.contains(delay)) ++delay;  // if all are taken, change refuses
    const Synapse synapse{action.from, action.to, action.weight, delay};
    circuit.synapses.push_back(synapse);
    if (change(state, std::move(circuit))) state.selection = {{}, {keyOf(synapse)}};
}

void apply(AppState& state, const MoveSelection& action) {
    change(state, withMove(state.circuit, state.selection, action.offset, action.connect));
}

void apply(AppState& state, const DeleteSelection&) {
    change(state, without(state.circuit, state.selection));
}

void apply(AppState& state, const ReverseSelection&) {
    Selection reversed{state.selection.neurons, {}};
    for (const SynapseKey& s : state.selection.synapses) reversed.synapses.insert({s.to, s.from, s.delay});
    if (change(state, withReversed(state.circuit, state.selection))) {
        state.selection = std::move(reversed);
    }
}

void startPlacing(AppState& state, Circuit piece) {
    if (!piece.neurons.empty()) state.placing = centered(std::move(piece));
}

void apply(AppState& state, const Paste& action) {
    ReadResult read = parseHxn(action.text);
    if (!read.circuit || read.circuit->neurons.empty()) {
        state.message = "niente da incollare: gli appunti non contengono neuroni";
        return;
    }
    startPlacing(state, std::move(*read.circuit));
}

void apply(AppState& state, const Duplicate&) {
    startPlacing(state, partOf(state.circuit, state.selection));
}

void apply(AppState& state, const Insert&) { state.dialog = FileDialog::Insert; }

void apply(AppState& state, const InsertFile& action) {
    state.dialog.reset();
    ReadResult file = readHxn(action.path);
    if (file.circuit && file.circuit->neurons.empty()) file = {std::nullopt, "non contiene neuroni"};
    if (!file.circuit) {
        state.message = action.path.filename().string() + ": " + file.error;
        return;
    }
    startPlacing(state, std::move(*file.circuit));
}

void apply(AppState& state, const Place& action) {
    if (!state.placing) return;
    const Circuit& piece = *state.placing;
    const auto count = static_cast<std::int64_t>(piece.neurons.size());
    if (state.nextId + count > std::numeric_limits<std::int32_t>::max()) {
        state.message = "id esauriti: il circuito contiene già il più grande possibile";
        return;
    }
    const std::int32_t first = state.nextId;
    if (!change(state, withPiece(state.circuit, piece, first, action.position, action.connect))) return;
    state.nextId = static_cast<std::int32_t>(first + count);
    state.selection = {};
    for (std::int32_t id = first; id < state.nextId; ++id) state.selection.neurons.insert(id);
    state.placing.reset();
}

void apply(AppState& state, const CancelPlacing&) { state.placing.reset(); }

void apply(AppState& state, const Undo&) {
    if (auto circuit = state.history.undo(state.circuit)) replaceCircuit(state, std::move(*circuit));
}

void apply(AppState& state, const Redo&) {
    if (auto circuit = state.history.redo(state.circuit)) replaceCircuit(state, std::move(*circuit));
}

void apply(AppState& state, const SetLabel& action) {
    changeNeurons(state, [&](Neuron& n) { n.label = action.label; });
}

void apply(AppState& state, const SetThreshold& action) {
    changeNeurons(state, [&](Neuron& n) {
        n.threshold = action.value;
        n.leak = std::min(n.leak, std::max(0, action.value - 1));  // P7 of docs/MODEL.md
    });
}

void apply(AppState& state, const SetRefractory& action) {
    changeNeurons(state, [&](Neuron& n) { n.refractory = action.value; });
}

void apply(AppState& state, const SetLeak& action) {
    changeNeurons(state, [&](Neuron& n) { n.leak = action.value; });
}

void apply(AppState& state, const SetStimulus& action) {
    changeNeurons(state, [&](Neuron& n) { n.stimulus = action.times; });
}

void apply(AppState& state, const SetWeight& action) {
    changeSynapses(state, [&](Synapse& s) { s.weight = action.value; });
}

void apply(AppState& state, const SetDelay& action) {
    changeSynapses(state, [&](Synapse& s) { s.delay = action.value; });
}

void apply(AppState& state, const RejectInput& action) { state.message = action.message; }

// ---------------------------------------------------------------- selection

void apply(AppState& state, const SelectNeuron& action) {
    if (!action.extend) state.selection = {};
    select(state.selection.neurons, action.id);
    state.selection = restricted(state.selection, state.circuit);
}

void apply(AppState& state, const SelectSynapse& action) {
    if (!action.extend) state.selection = {};
    select(state.selection.synapses, action.synapse);
    state.selection = restricted(state.selection, state.circuit);
}

void apply(AppState& state, const SelectParallel& action) {
    if (!action.extend) state.selection = {};
    std::set<SynapseKey>& selected = state.selection.synapses;
    std::set<SynapseKey> added;
    for (const Synapse& s : state.circuit.synapses) {
        if (s.from == action.from && s.to == action.to && !selected.contains(keyOf(s))) {
            added.insert(keyOf(s));
        }
    }
    if (added.empty()) {
        std::erase_if(selected, [&](const SynapseKey& s) {
            return s.from == action.from && s.to == action.to;
        });
    }
    selected.merge(added);
}

void apply(AppState& state, const SelectArea& action) {
    if (!action.extend) state.selection = {};
    for (const Neuron& neuron : state.circuit.neurons) {
        const Point p = toPlane(neuron.position);
        if (p.x >= action.min.x && p.x <= action.max.x && p.y >= action.min.y &&
            p.y <= action.max.y) {
            state.selection.neurons.insert(neuron.id);
        }
    }
}

void apply(AppState& state, const ClearSelection&) { state.selection = {}; }

void apply(AppState& state, const SelectNext& action) {
    Selection next = nextSelection(state.circuit, state.selection, action.forward);
    if (next == state.selection) return;
    state.selection = std::move(next);
    const auto center = [&](std::int32_t id) {
        return toPlane(std::ranges::find(state.circuit.neurons, id, &Neuron::id)->position);
    };
    Point shown;
    if (!state.selection.neurons.empty()) {
        shown = center(*state.selection.neurons.begin());
    } else {
        const SynapseKey synapse = *state.selection.synapses.begin();
        const Point from = center(synapse.from);
        const Point to = center(synapse.to);
        shown = {(from.x + to.x) / 2, (from.y + to.y) / 2};
    }
    const Point p = toScreen(state.camera, shown);
    if (std::abs(p.x) <= action.canvasSize.x / 2 && std::abs(p.y) <= action.canvasSize.y / 2) return;
    state.camera.center = shown;
    state.autoFit = false;
}

void apply(AppState& state, const FindNeuron& action) {
    if (action.text.empty()) return;
    std::optional<std::int32_t> previous;
    if (action.next && !state.selection.neurons.empty()) previous = *state.selection.neurons.rbegin();
    const Neuron* found = findLabel(state.circuit, action.text, previous);
    if (!found) {
        state.message = "nessuna etichetta contiene \"" + action.text + "\"";
        return;
    }
    state.selection = {{found->id}, {}};
    state.camera.center = toPlane(found->position);
    state.autoFit = false;
}

// ---------------------------------------------------------------- simulation

void apply(AppState& state, const Run&) { state.running = true; }

void apply(AppState& state, const Pause&) { pause(state); }

void apply(AppState& state, const StepOnce&) {
    pause(state);
    state.session.goTo(state.session.nextStep());
    seek(state.session);
}

void apply(AppState& state, const Reset&) {
    pause(state);
    rewind(state, compile(state.circuit));
}

void apply(AppState& state, const SetSpeed& action) {
    if (std::find(kSpeeds.begin(), kSpeeds.end(), action.stepsPerSecond) == kSpeeds.end()) {
        state.message = "velocità non prevista: " + std::to_string(action.stepsPerSecond);
        return;
    }
    state.speed = action.stepsPerSecond;
}

void apply(AppState& state, const PulseSelection&) {
    for (std::size_t i = 0; i < state.circuit.neurons.size(); ++i) {
        if (state.selection.neurons.contains(state.circuit.neurons[i].id)) {
            state.session.pulse(static_cast<std::int32_t>(i));
        }
    }
}

void apply(AppState& state, const GoToStep& action) {
    if (action.step < state.session.firstKnown() || action.step >= state.session.known()) return;
    pause(state);
    state.session.goTo(action.step);
    seek(state.session);
}

// ---------------------------------------------------------------- camera

void apply(AppState& state, const PanCamera& action) {
    state.camera = panned(state.camera, action.pixels);
    state.autoFit = false;
}

void apply(AppState& state, const ZoomCamera& action) {
    state.camera = zoomed(state.camera, action.factor, action.cursor);
    state.autoFit = false;
}

void apply(AppState& state, const ShowAll&) {
    state.autoFit = true;
    state.fittedSize = {};
}

void apply(AppState& state, const FitCamera& action) {
    state.camera = fitted(state.circuit, action.canvasSize);
    state.fittedSize = action.canvasSize;
}

template <typename T>
constexpr bool kMovesCamera = std::is_same_v<T, PanCamera> || std::is_same_v<T, ZoomCamera> ||
                              std::is_same_v<T, ShowAll> || std::is_same_v<T, FitCamera>;

}  // namespace

void update(AppState& state, const Action& action) {
    std::visit(
        [&]<typename T>(const T& a) {
            // An error stays visible until the user does something else.
            if constexpr (!kMovesCamera<T>) state.message.clear();
            apply(state, a);
        },
        action);
}

std::vector<std::int32_t> observed(const AppState& state) {
    const auto& selected = state.selection.neurons;
    std::vector<std::int32_t> indices;
    for (std::size_t i = 0; i < state.circuit.neurons.size(); ++i) {
        const Neuron& neuron = state.circuit.neurons[i];
        if (selected.contains(neuron.id) || (selected.size() < 2 && !neuron.label.empty())) {
            indices.push_back(static_cast<std::int32_t>(i));
        }
    }
    return indices;
}

bool needsFit(const AppState& state, Point canvasSize) {
    return state.autoFit && state.fittedSize != canvasSize;
}

void tick(AppState& state, double seconds) {
    if (state.session.seeking()) {
        seek(state.session);
        return;
    }
    if (!state.running) return;

    const auto deadline = Clock::now() + kFrameBudget;
    if (state.speed == kMaximumSpeed) {
        state.pendingSteps = 0;
        do {
            state.session.step();
        } while (Clock::now() < deadline);
        return;
    }
    // After a long stop, as behind a file dialog, do not jump ahead.
    state.pendingSteps += std::min(seconds, 0.5) * state.speed;
    while (state.pendingSteps >= 1) {
        state.session.step();
        state.pendingSteps -= 1;
        if (Clock::now() >= deadline) {
            // Too slow for this speed: drop the backlog instead of chasing it.
            state.pendingSteps -= std::floor(state.pendingSteps);
        }
    }
}

}  // namespace hexaxon
