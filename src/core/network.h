#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/circuit.h"

namespace hexaxon {

// What is computed: dense indices, no positions, labels or ids. Neuron i is
// circuit.neurons[i]. Two networks compare equal when they compute the same
// thing for the same order of neurons.
struct Network {
    struct Pulse {
        std::int32_t time = 0;
        std::int32_t neuron = 0;

        auto operator<=>(const Pulse&) const = default;
    };

    std::vector<std::int32_t> threshold;
    std::vector<std::int32_t> refractory;
    std::vector<std::int32_t> leak;
    std::vector<Pulse> stimulus;  // sorted by time

    // Synapses leaving neuron i are [firstSynapse[i], firstSynapse[i + 1]),
    // sorted by target.
    std::vector<std::size_t> firstSynapse;
    std::vector<std::int32_t> target;
    std::vector<std::int32_t> weight;
    std::vector<std::int32_t> delay;

    std::size_t size() const { return threshold.size(); }

    bool operator==(const Network&) const = default;
};

// The circuit must be valid (see findError).
Network compile(const Circuit& circuit);

}  // namespace hexaxon
