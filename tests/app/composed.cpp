#include "app/composed.h"

#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "app/state.h"

namespace hexaxon::test {

namespace {

using Ids = std::map<std::string, std::int32_t>;  // by label in the original module

// Someone using the editor who never makes mistakes.
class Editor {
public:
    template <typename... Actions>
    void send(const Actions&... actions) {
        (sendOne(actions), ...);
    }

    // `x2` counts half steps, as in tools/reference_model.py.
    static Hex at(int x2, int r) { return {(x2 - r) / 2, r}; }

    // The copies would all have the same labels and the stimuli of the demo.
    Ids insert(const std::string& module, Hex position) {
        send(InsertFile{std::string(HEXAXON_SOURCE_DIR) + "/examples/" + module + ".hxn"},
             Place{position, false});
        Ids ids;
        for (const Neuron& n : state_.circuit.neurons) {
            if (state_.selection.neurons.contains(n.id)) ids[n.label] = n.id;
        }
        send(SetLabel{""}, SetStimulus{{}});
        return ids;
    }

    std::int32_t neuron(const std::string& label, Hex position) {
        send(AddNeuron{position, false}, SetLabel{label});
        return *state_.selection.neurons.begin();
    }

    void label(std::int32_t id, const std::string& text) { send(SelectNeuron{id, false}, SetLabel{text}); }
    void threshold(std::int32_t id, std::int32_t value) { send(SelectNeuron{id, false}, SetThreshold{value}); }
    void stimulus(std::int32_t id, std::vector<std::int32_t> times) {
        send(SelectNeuron{id, false}, SetStimulus{std::move(times)});
    }
    // Fires only when two inputs arrive together.
    void both(std::int32_t id) { send(SelectNeuron{id, false}, SetThreshold{2}, SetLeak{1}); }

    void connect(std::int32_t from, std::int32_t to, std::int32_t weight = 1, std::int32_t delay = 1) {
        send(AddSynapse{from, to, weight > 0 ? 1 : -1}, SetWeight{weight}, SetDelay{delay});
    }

    const Circuit& circuit() const { return state_.circuit; }

private:
    void sendOne(const Action& action) {
        update(state_, action);
        if (!state_.message.empty()) throw std::runtime_error(state_.message);
    }

    AppState state_;
};

}  // namespace

Circuit sortingNetwork() {
    Editor e;
    // The shorter train goes up at every comparator.
    Ids a = e.insert("comparator", Editor::at(9, 5));
    Ids b = e.insert("comparator", Editor::at(9, 17));
    Ids c = e.insert("comparator", Editor::at(33, 5));
    Ids d = e.insert("comparator", Editor::at(33, 17));
    Ids m = e.insert("comparator", Editor::at(57, 11));
    e.label(a.at("a"), "in1");
    e.label(a.at("b"), "in2");
    e.label(b.at("a"), "in3");
    e.label(b.at("b"), "in4");
    e.stimulus(a.at("a"), {0, 1, 2, 3, 4, 5, 6});
    e.stimulus(a.at("b"), {0, 1});
    e.stimulus(b.at("a"), {0, 1, 2, 3, 4});
    e.stimulus(b.at("b"), {0, 1, 2});
    e.connect(a.at("min"), c.at("a"));
    e.connect(b.at("min"), c.at("b"));
    e.connect(a.at("max"), d.at("a"));
    e.connect(b.at("max"), d.at("b"));
    e.connect(c.at("max"), m.at("a"));
    e.connect(d.at("min"), m.at("b"));

    // The first and the last skip a comparator: the delay lines them up.
    constexpr int kComparator = 14;
    e.connect(c.at("min"), e.neuron("out1", Editor::at(72, 2)), 1, 1 + kComparator);
    e.connect(m.at("min"), e.neuron("out2", Editor::at(72, 8)));
    e.connect(m.at("max"), e.neuron("out3", Editor::at(72, 14)));
    e.connect(d.at("max"), e.neuron("out4", Editor::at(72, 20)), 1, 1 + kComparator);
    return e.circuit();
}

Circuit turingMachine() {
    constexpr int kCells = 8;
    constexpr int kWidth = 18;                // half steps per cell
    constexpr int kMiddle = kWidth * 4 - 4;
    constexpr std::int32_t kWriting = 20;     // the head stays for at least this long
    constexpr std::int32_t kNoSymbol = 30;    // by then a symbol has been recognized

    Editor e;
    const std::int32_t symbol = e.neuron("symbol", Editor::at(kMiddle - 24, 28));
    const std::int32_t pen = e.neuron("pen", Editor::at(kMiddle + 20, 28));
    const std::int32_t echo = e.neuron("", Editor::at(kMiddle + 16, 30));
    const std::int32_t move = e.neuron("move", Editor::at(kMiddle + 20, 34));
    const std::int32_t arrive = e.neuron("", Editor::at(kMiddle + 28, 28));
    const std::int32_t waiting = e.neuron("", Editor::at(kMiddle + 28, 32));
    const std::int32_t halt = e.neuron("halt", Editor::at(kMiddle + 36, 32));
    e.both(halt);

    // 0 has one spike and becomes 1, which has two.
    Ids zero = e.insert("detector", Editor::at(kMiddle, 28));
    Ids one = e.insert("detector", Editor::at(kMiddle, 36));
    e.threshold(zero.at("ge"), 1);
    e.threshold(zero.at("gt"), 2);
    e.threshold(one.at("ge"), 2);
    e.threshold(one.at("gt"), 3);
    for (const Ids& detector : {zero, one}) {
        const std::int32_t found = detector.at("out");
        e.connect(symbol, detector.at("in"));
        e.connect(found, pen);
        e.connect(found, move, 1, kWriting);
        e.connect(found, waiting, -2);
    }
    e.connect(zero.at("out"), echo);
    e.connect(echo, pen);

    // Halts if no symbol comes out of the cell.
    e.connect(arrive, waiting);
    e.connect(waiting, waiting);
    e.connect(waiting, halt);
    e.connect(arrive, halt, 1, kNoSymbol);

    const std::vector<std::vector<std::int32_t>> kSymbols = {{0}, {0, 1}};  // 0 and 1
    const std::vector<std::size_t> tape = {1, 0, 1, 1, 0};
    std::int32_t leaving = 0;
    for (int i = 0; i < kCells; ++i) {
        const std::string number = std::to_string(i + 1);
        Ids cell = e.insert("memory", Editor::at(i * kWidth + 4, 4));
        Ids head = e.insert("fsm", Editor::at(i * kWidth + 6, 18));
        e.label(cell.at("write"), "write" + number);
        e.label(cell.at("cell"), "cell" + number);
        e.label(head.at("unlocked"), "head" + number);
        e.stimulus(head.at("locked"), {0});  // the head is elsewhere
        const auto k = static_cast<std::size_t>(i);
        if (k < tape.size()) e.stimulus(cell.at("write"), kSymbols[tape[k]]);

        // Every cell hears the pen; only the one under the head obeys.
        e.both(cell.at("write"));
        e.connect(pen, cell.at("write"));
        e.connect(head.at("unlocked"), cell.at("write"));
        e.connect(move, head.at("push"));
        e.connect(head.at("coinT"), cell.at("read"));
        e.connect(head.at("coinT"), arrive);
        e.connect(cell.at("out"), symbol);
        if (i == 0) {
            e.stimulus(head.at("coin"), {20});  // once the tape is written
        } else {
            e.connect(leaving, head.at("coin"));
        }
        leaving = head.at("pushT");
    }
    e.connect(leaving, halt, 2);  // past the last cell
    return e.circuit();
}

}  // namespace hexaxon::test
