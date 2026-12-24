#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "core/hex.h"

namespace hexaxon {

// Ranges from docs/MODEL.md and docs/SPEC.md.
inline constexpr std::int32_t kMaxThreshold = 1'000'000;
inline constexpr std::int32_t kMaxRefractory = 1'000'000;
inline constexpr std::int32_t kMaxWeight = 1'000'000;  // absolute value
inline constexpr std::int32_t kMaxDelay = 1'000;
inline constexpr std::int32_t kMaxCoordinate = 1'000'000;  // absolute value

struct Neuron {
    std::int32_t id = 0;
    Hex position;
    std::string label;
    std::int32_t threshold = 1;
    std::int32_t refractory = 0;
    std::int32_t leak = 0;
    std::vector<std::int32_t> stimulus;  // strictly increasing

    bool operator==(const Neuron&) const = default;
};

struct Synapse {
    std::int32_t from = 0;
    std::int32_t to = 0;
    std::int32_t weight = 1;
    std::int32_t delay = 1;

    bool operator==(const Synapse&) const = default;
};

// What the user draws and saves. Synapses refer to neurons by id.
struct Circuit {
    std::vector<Neuron> neurons;
    std::vector<Synapse> synapses;

    bool operator==(const Circuit&) const = default;
};

// Returns a message (in Italian, shown to the user) naming the first invalid
// element, or nothing if the circuit is valid.
std::optional<std::string> findError(const Circuit& circuit);

}  // namespace hexaxon
