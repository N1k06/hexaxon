#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/network.h"

namespace hexaxon {

// What happens to one neuron in one step of docs/MODEL.md.
struct NeuronStep {
    bool spike = false;
    std::int64_t reached = 0;  // u: the potential before the reset, 0 if refractory
};

inline NeuronStep advance(std::int32_t threshold, std::int32_t refractory, std::int32_t leak,
                          std::int64_t input, std::int32_t& potential, std::int32_t& remaining) {
    if (remaining > 0) {
        --remaining;
        return {};
    }
    const std::int64_t kept = std::max(0, potential - leak);
    const std::int64_t u = std::max<std::int64_t>(0, kept + input);
    if (u >= threshold) {
        potential = 0;
        remaining = refractory;
        return {true, u};
    }
    potential = static_cast<std::int32_t>(u);
    return {false, u};
}

// Runs a network according to docs/MODEL.md. Starts before t = 0.
class Simulator {
public:
    explicit Simulator(Network network);

    // Computes step t = time() and advances the time.
    void step();

    // Sends an impulse to a neuron at the next step, as if it were in its stimulus.
    void pulse(std::int32_t neuron);

    const Network& network() const { return network_; }
    std::int64_t time() const { return time_; }  // next step to compute

    // State after the last step, by neuron index.
    const std::vector<std::int32_t>& spikes() const { return spikes_; }  // increasing indices
    const std::vector<std::int32_t>& potential() const { return potential_; }
    const std::vector<std::int32_t>& refractory() const { return refractory_; }

private:
    Network network_;
    std::int64_t time_ = 0;
    std::vector<std::int32_t> spikes_;
    std::vector<std::int32_t> potential_;
    std::vector<std::int32_t> refractory_;

    // Spikes in flight: row t % slots_ holds, for each neuron, the sum of the
    // weights arriving at step t. There are (longest delay + 1) rows.
    std::size_t slots_ = 1;
    std::vector<std::int64_t> arriving_;
    std::size_t nextPulse_ = 0;
    std::vector<std::int32_t> pulses_;  // manual impulses for the next step
};

}  // namespace hexaxon
