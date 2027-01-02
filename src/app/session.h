#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "core/simulator.h"

namespace hexaxon {

// Why a neuron fired: the terms of the sum in docs/MODEL.md.
struct Cause {
    struct Input {
        std::int32_t source = 0;  // neuron index
        std::int32_t weight = 0;
        std::int64_t sent = 0;  // step in which the source fired
    };

    std::int64_t kept = 0;  // potential left from before, after the leak
    bool stimulus = false;
    bool impulse = false;  // manual, when there is no stimulus at the same step
    std::vector<Input> inputs;
    std::int64_t total = 0;
};

struct TracePoint {
    std::int64_t step = 0;
    std::int64_t reached = 0;  // potential before the reset, 0 if refractory
    bool spike = false;
};

// A run of the current circuit. It remembers the spikes of the last steps and
// can go back to any of them, by running again from the beginning.
class Session {
public:
    static constexpr std::int64_t kHistory = 10'000;  // steps in the raster

    explicit Session(Network network);

    void step();
    // Impulse at nextStep(). Steps already known from there on are forgotten.
    void pulse(std::int32_t neuron);
    // Whether there is a manual impulse at nextStep().
    bool impulseWaiting(std::int32_t neuron) const { return hasImpulse(neuron, nextStep()); }

    // Asks for the state after a step. It takes calls to step() while seeking().
    void goTo(std::int64_t step);
    bool seeking() const { return lastStep() < target_; }

    const Simulator& simulator() const { return simulator_; }
    std::int64_t lastStep() const { return simulator_.time() - 1; }  // -1 before t = 0
    std::int64_t nextStep() const { return (seeking() ? target_ : lastStep()) + 1; }

    // Neurons that fired `age` steps before the last one, for 0 <= age <= memory().
    // Older spikes have already arrived.
    const std::vector<std::int32_t>& firedBefore(std::int64_t age) const;
    // By neuron index: steps since its last spike, or more than memory() if
    // none is remembered. A synapse carries a spike when this is below its delay.
    std::vector<std::int64_t> sinceSpike() const;
    std::int64_t memory() const { return static_cast<std::int64_t>(recent_.size()) - 1; }

    // Steps in the raster: firstKnown() <= t < known(). They may go beyond the
    // last step, after going back.
    std::int64_t firstKnown() const;
    std::int64_t known() const { return base_ + static_cast<std::int64_t>(steps_.size()); }
    const std::vector<std::int32_t>& spikesAt(std::int64_t step) const;

    // Potential of a neuron at the known steps in [first, last].
    std::vector<TracePoint> trace(std::int32_t neuron, std::int64_t first, std::int64_t last) const;

    // If the neuron fired at the last step.
    std::optional<Cause> explain(std::int32_t neuron) const;

private:
    struct Snapshot {
        std::int64_t time = 0;  // state before this step
        std::vector<std::int32_t> potential;
        std::vector<std::int32_t> refractory;
    };

    bool hasStimulus(std::int32_t neuron, std::int64_t step) const;
    bool hasImpulse(std::int32_t neuron, std::int64_t step) const;
    void remember();
    void forgetOldest();

    Simulator simulator_;
    std::int64_t target_ = -1;
    std::map<std::int64_t, std::set<std::int32_t>> impulses_;  // manual, by step
    std::vector<std::vector<std::int32_t>> recent_;  // step t is in recent_[t % size]
    std::vector<std::int32_t> potentialBefore_;      // before the last step

    std::deque<std::vector<std::int32_t>> steps_;  // spikes of step base_ + k
    std::int64_t base_ = 0;
    std::size_t storedSpikes_ = 0;
    std::deque<Snapshot> snapshots_;  // where trace() can start from
};

}  // namespace hexaxon
