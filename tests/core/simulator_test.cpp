#include "core/simulator.h"

#include <doctest/doctest.h>

using namespace hexaxon;

namespace {

Circuit pair() {
    Circuit c;
    c.neurons = {{.id = 5, .position = {0, 0}, .stimulus = {0}}, {.id = 2, .position = {3, 0}}};
    c.synapses = {{.from = 5, .to = 2, .weight = 1, .delay = 3}, {.from = 5, .to = 5, .weight = -2}};
    return c;
}

}  // namespace

TEST_CASE("compile ignores the drawing and the order of the synapses") {
    const Network network = compile(pair());

    Circuit drawing = pair();
    drawing.neurons[0].position = {9, 9};
    drawing.neurons[0].label = "x";
    drawing.neurons[0].id = 8;
    drawing.synapses = {{.from = 8, .to = 8, .weight = -2}, {.from = 8, .to = 2, .delay = 3}};
    CHECK(compile(drawing) == network);

    Circuit slower = pair();
    slower.synapses[0].delay = 4;
    CHECK_FALSE(compile(slower) == network);
    Circuit stimulated = pair();
    stimulated.neurons[1].stimulus = {1};
    CHECK_FALSE(compile(stimulated) == network);
}

TEST_CASE("a spike arrives after the delay") {
    Simulator simulator(compile(pair()));
    CHECK(simulator.time() == 0);
    CHECK(simulator.spikes().empty());
    std::vector<std::vector<std::int32_t>> raster;
    for (int t = 0; t < 8; ++t) {
        simulator.step();
        raster.push_back(simulator.spikes());
    }
    CHECK(simulator.time() == 8);
    CHECK(raster == std::vector<std::vector<std::int32_t>>{{0}, {}, {}, {1}, {}, {}, {}, {}});
}

TEST_CASE("an empty network runs") {
    Simulator simulator(compile(Circuit{}));
    simulator.step();
    CHECK(simulator.spikes().empty());
}

TEST_CASE("inputs beyond 32 bits are summed exactly") {
    // 3000 synapses of weight 10^6 add up to 3 * 10^9; a balanced inhibition cancels them.
    for (const bool balanced : {false, true}) {
        Circuit c;
        c.neurons.push_back({.id = 1, .threshold = kMaxThreshold});
        for (int i = 0; i < 6000; ++i) {
            const bool excites = i < 3000;
            c.neurons.push_back({.id = i + 2, .position = {i + 1, 0}, .stimulus = {0}});
            if (excites || balanced) {
                c.synapses.push_back({i + 2, 1, excites ? kMaxWeight : -kMaxWeight, 1});
            }
        }
        REQUIRE_FALSE(findError(c));
        Simulator simulator(compile(c));
        simulator.step();
        simulator.step();
        CHECK(simulator.spikes().size() == (balanced ? 0 : 1));
    }
}

TEST_CASE("a manual impulse acts like a stimulus at the next step, at most once") {
    Circuit c;
    c.neurons = {{.id = 1, .threshold = 3, .stimulus = {2}}, {.id = 2, .position = {2, 0}, .threshold = 2}};
    c.synapses = {{.from = 1, .to = 2, .weight = 1}};
    Simulator simulator(compile(c));
    const std::vector<std::int32_t> first = {0};
    simulator.pulse(0);
    simulator.pulse(0);
    simulator.step();
    CHECK(simulator.spikes() == first);
    simulator.step();
    CHECK(simulator.spikes().empty());
    simulator.pulse(0);  // together with the stimulus at t = 2
    simulator.step();
    CHECK(simulator.spikes() == first);
    CHECK(simulator.potential()[0] == 0);
    simulator.step();
    CHECK(simulator.spikes() == std::vector<std::int32_t>{1});
}
