#include "app/edit.h"

#include <doctest/doctest.h>

#include "app/history.h"

using namespace hexaxon;

namespace {

Circuit at(std::initializer_list<Hex> positions) {
    Circuit c;
    for (const Hex p : positions) {
        c.neurons.push_back({.id = static_cast<std::int32_t>(c.neurons.size()) + 1, .position = p});
    }
    return c;
}

}  // namespace

TEST_CASE("a new neuron receives from all its neighbours") {
    Circuit c;
    for (const Hex n : kNeighbours) {
        c.neurons.push_back({.id = static_cast<std::int32_t>(c.neurons.size()) + 1, .position = n});
    }
    // ids: E 1, SE 2, SW 3, W 4, NW 5, NE 6
    const Circuit after = withNeuron(c, 9, {0, 0}, true);
    CHECK_FALSE(findError(after));
    std::set<SynapseEnds> made;
    for (const Synapse& s : after.synapses) {
        CHECK(s.weight == 1);
        CHECK(s.delay == 1);
        made.insert({s.from, s.to});
    }
    CHECK(made == std::set<SynapseEnds>{{1, 9}, {2, 9}, {3, 9}, {4, 9}, {5, 9}, {6, 9}});
    CHECK(withNeuron(c, 9, {0, 0}, false).synapses.empty());
}

TEST_CASE("a contact goes from the older neuron to the newer one, on any side") {
    const std::vector<Synapse> expected{{1, 2, 1, 1}};
    for (const Hex side : kNeighbours) {
        CHECK(withNeuron(at({{0, 0}}), 2, side, true).synapses == expected);
        // Whichever of the two is moved next to the other.
        const Circuit apart = at({{0, 0}, side + Hex{0, 5}});
        CHECK(withMove(apart, {{2}, {}}, {0, -5}, true).synapses == expected);
        CHECK(withMove(apart, {{1}, {}}, {0, 5}, true).synapses == expected);
    }
    // Pasted neurons are the newest.
    CHECK(withPiece(at({{0, 0}}), at({{0, 0}}), 2, {-1, 0}, true).synapses == expected);
}

TEST_CASE("contacts are not created twice, nor between old neighbours") {
    // 1 and 2 are neighbours without a synapse; 3 is linked to 2 from afar.
    Circuit c = at({{0, 0}, {1, 0}, {5, 0}, {9, 0}});
    c.synapses = {{3, 2, -4, 7}};
    CHECK(withMove(c, {{1, 2}, {}}, {0, 3}, true).synapses == c.synapses);
    // 3 becomes a neighbour of 2: its synapse stays as it is.
    CHECK(withMove(c, {{3}, {}}, {-3, 0}, true).synapses == c.synapses);
    // 4 becomes a neighbour of 3.
    const Circuit moved = withMove(c, {{4}, {}}, {-3, 0}, true);
    CHECK(moved.synapses == std::vector<Synapse>{{3, 2, -4, 7}, {3, 4, 1, 1}});
    CHECK(withMove(c, {{4}, {}}, {-3, 0}, false).synapses == c.synapses);
    // Moving away keeps the synapse.
    CHECK(withMove(moved, {{4}, {}}, {0, 5}, true).synapses == moved.synapses);
    CHECK(newContacts(c, c).empty());
}

TEST_CASE("deleting a neuron deletes its synapses") {
    Circuit c = at({{0, 0}, {3, 0}, {6, 0}});
    c.synapses = {{1, 2}, {2, 3}, {3, 1}, {1, 1}};
    CHECK(without(c, {{2}, {}}).synapses == std::vector<Synapse>{{3, 1}, {1, 1}});
    CHECK(without(c, {{2}, {}}).neurons.size() == 2);
    CHECK(without(c, {{}, {{1, 1}}}).synapses.size() == 3);
}

TEST_CASE("text of the inspector") {
    CHECK(parseInteger("12") == 12);
    CHECK(parseInteger(" -3 ") == -3);
    CHECK(parseInteger("−3") == -3);
    CHECK(parseInteger("+3") == 3);
    for (const char* bad : {"", " ", "a", "3a", "3 4", "1.5", "+-3", "--3", "99999999999"}) {
        CAPTURE(bad);
        CHECK_FALSE(parseInteger(bad));
    }
    using Times = std::vector<std::int32_t>;
    CHECK(parseTimes("") == Times{});
    CHECK(parseTimes("0, 1,2  5") == Times{0, 1, 2, 5});
    CHECK(parseTimes("5, 2, 5") == Times{2, 5});
    CHECK_FALSE(parseTimes("1, x"));
    CHECK(formatTimes({0, 1, 20}) == "0, 1, 20");
    CHECK(formatTimes({}) == "");
}

TEST_CASE("the history keeps at most 100 circuits") {
    History history;
    CHECK_FALSE(history.undo({}));
    const auto numbered = [](int n) { return at({{n, 0}}); };
    for (int i = 0; i < 150; ++i) history.record(numbered(i));
    Circuit current = numbered(150);
    int undone = 0;
    while (auto previous = history.undo(current)) {
        current = *previous;
        ++undone;
    }
    CHECK(undone == 100);
    CHECK(current == numbered(50));
    CHECK(history.redo(current) == numbered(51));
    history.record(numbered(51));
    CHECK_FALSE(history.canRedo());
}
