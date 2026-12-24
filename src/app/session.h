#pragma once

#include <cstdint>
#include <vector>

#include "core/simulator.h"

namespace hexaxon {

// A run of the current circuit, with the spikes still travelling.
class Session {
public:
    explicit Session(Network network);

    void step();
    void pulse(std::int32_t neuron) { simulator_.pulse(neuron); }

    const Simulator& simulator() const { return simulator_; }
    std::int64_t lastStep() const { return simulator_.time() - 1; }  // -1 before t = 0

    // Neurons that fired `age` steps before the last one, for 0 <= age < memory().
    // Any spike older than memory() - 1 steps has already arrived.
    const std::vector<std::int32_t>& firedBefore(std::int64_t age) const;
    std::int64_t memory() const { return static_cast<std::int64_t>(recent_.size()); }

private:
    Simulator simulator_;
    std::vector<std::vector<std::int32_t>> recent_;  // step t is in recent_[t % memory()]
};

}  // namespace hexaxon
