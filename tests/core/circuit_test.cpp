#include "core/circuit.h"

#include <doctest/doctest.h>

using namespace hexaxon;

namespace {

Circuit valid() {
    Circuit c;
    c.neurons = {{.id = 1, .position = {0, 0}, .label = "a", .stimulus = {0, 3}},
                 {.id = 7, .position = {1, 0}, .label = "b", .threshold = 4, .leak = 3}};
    c.synapses = {{.from = 1, .to = 7}, {.from = 7, .to = 1}, {.from = 1, .to = 1}};
    return c;
}

template <typename Change>
std::string errorAfter(Change change) {
    Circuit c = valid();
    change(c);
    return findError(c).value_or("");
}

}  // namespace

TEST_CASE("valid circuits have no error") {
    CHECK_FALSE(findError(Circuit{}));
    CHECK_FALSE(findError(valid()));
    CHECK(errorAfter([](Circuit& c) {
        c.neurons[0].id = 2147483647;
        c.neurons[0].position = {-1'000'000, 1'000'000};
        c.neurons[0].threshold = 1'000'000;
        c.neurons[0].refractory = 1'000'000;
        c.neurons[0].leak = 999'999;
        c.neurons[0].stimulus = {2147483647};
        c.synapses = {{2147483647, 7, -1'000'000, 1'000}, {7, 7, 1'000'000, 1}};
    }) == "");
}

TEST_CASE("one synapse for each delay is allowed, loops included") {
    CHECK(errorAfter([](Circuit& c) {
        c.synapses = {{1, 7, 1, 1}, {1, 7, -1, 2}, {1, 7, 1, 1'000}, {7, 1, 1, 1}, {7, 1, 1, 2},
                      {1, 1, 1, 1}, {1, 1, 1, 2}};
    }) == "");
    CHECK(errorAfter([](Circuit& c) { c.synapses.push_back({1, 1, -2, 1}); }) ==
          "sinapsi 1 → 1: ne esiste già una con ritardo 1");
}

TEST_CASE("neuron errors name the neuron") {
    CHECK(errorAfter([](Circuit& c) { c.neurons[1].id = 0; }) ==
          "neurone 0: id deve essere positivo");
    CHECK(errorAfter([](Circuit& c) { c.neurons[1].id = 1; }) ==
          "neurone 1: id usato da più neuroni");
    CHECK(errorAfter([](Circuit& c) { c.neurons[1].position = {0, 0}; }) ==
          "neurone 7: posizione (0, 0) già occupata dal neurone 1");
    CHECK(errorAfter([](Circuit& c) { c.neurons[1].position.q = 1'000'001; }) ==
          "neurone 7: q 1000001 fuori intervallo (da -1000000 a 1000000)");
    CHECK(errorAfter([](Circuit& c) { c.neurons[1].position.r = -1'000'001; }) ==
          "neurone 7: r -1000001 fuori intervallo (da -1000000 a 1000000)");
    CHECK(errorAfter([](Circuit& c) { c.neurons[0].threshold = 0; }) ==
          "neurone 1: threshold 0 fuori intervallo (da 1 a 1000000)");
    CHECK(errorAfter([](Circuit& c) { c.neurons[0].threshold = 1'000'001; }) != "");
    CHECK(errorAfter([](Circuit& c) { c.neurons[0].refractory = -1; }) != "");
    CHECK(errorAfter([](Circuit& c) { c.neurons[0].refractory = 1'000'001; }) != "");
    CHECK(errorAfter([](Circuit& c) { c.neurons[1].leak = -1; }) != "");
    CHECK(errorAfter([](Circuit& c) { c.neurons[1].leak = 4; }) ==
          "neurone 7: leak 4 fuori intervallo (da 0 a 3)");
}

TEST_CASE("stimulus times are strictly increasing and not negative") {
    CHECK(errorAfter([](Circuit& c) { c.neurons[0].stimulus = {-1}; }) ==
          "neurone 1: stimulus contiene un istante negativo (-1)");
    CHECK(errorAfter([](Circuit& c) { c.neurons[0].stimulus = {2, 2}; }) ==
          "neurone 1: stimulus deve essere in ordine crescente e senza doppioni (2 dopo 2)");
    CHECK(errorAfter([](Circuit& c) { c.neurons[0].stimulus = {5, 2}; }) != "");
}

TEST_CASE("synapse errors name the synapse") {
    CHECK(errorAfter([](Circuit& c) { c.synapses[0].to = 9; }) ==
          "sinapsi 1 → 9: il neurone 9 non esiste");
    CHECK(errorAfter([](Circuit& c) { c.synapses[0].from = 9; }) ==
          "sinapsi 9 → 7: il neurone 9 non esiste");
    CHECK(errorAfter([](Circuit& c) { c.synapses[0].weight = 0; }) ==
          "sinapsi 1 → 7: weight non può essere 0");
    CHECK(errorAfter([](Circuit& c) { c.synapses[0].weight = -1'000'001; }) != "");
    CHECK(errorAfter([](Circuit& c) { c.synapses[0].weight = 1'000'001; }) != "");
    CHECK(errorAfter([](Circuit& c) { c.synapses[0].delay = 0; }) ==
          "sinapsi 1 → 7: delay 0 fuori intervallo (da 1 a 1000)");
    CHECK(errorAfter([](Circuit& c) { c.synapses[0].delay = 1'001; }) != "");
    CHECK(errorAfter([](Circuit& c) { c.synapses.push_back({1, 7, 5, 1}); }) ==
          "sinapsi 1 → 7: ne esiste già una con ritardo 1");
}
