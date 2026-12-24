#include "core/simulator.h"

#include <algorithm>
#include <utility>

namespace hexaxon {

Simulator::Simulator(Network network) : network_(std::move(network)) {
    for (const std::int32_t delay : network_.delay) {
        slots_ = std::max(slots_, static_cast<std::size_t>(delay) + 1);
    }
    potential_.assign(network_.size(), 0);
    refractory_.assign(network_.size(), 0);
    arriving_.assign(slots_ * network_.size(), 0);
}

void Simulator::pulse(std::int32_t neuron) {
    pulses_.push_back(neuron);
}

void Simulator::step() {
    const std::size_t count = network_.size();
    const std::size_t slot = static_cast<std::size_t>(time_) % slots_;
    std::int64_t* input = arriving_.data() + slot * count;

    const auto& stimulus = network_.stimulus;
    for (; nextPulse_ < stimulus.size() && stimulus[nextPulse_].time == time_; ++nextPulse_) {
        pulses_.push_back(stimulus[nextPulse_].neuron);
    }
    // The stimulus is a set of times: at most one impulse per neuron and step.
    std::sort(pulses_.begin(), pulses_.end());
    pulses_.erase(std::unique(pulses_.begin(), pulses_.end()), pulses_.end());
    for (const std::int32_t neuron : pulses_) {
        const auto i = static_cast<std::size_t>(neuron);
        input[i] += network_.threshold[i];
    }
    pulses_.clear();

    spikes_.clear();
    for (std::size_t i = 0; i < count; ++i) {
        if (refractory_[i] > 0) {
            --refractory_[i];
            continue;
        }
        const std::int64_t kept = std::max(0, potential_[i] - network_.leak[i]);
        const std::int64_t u = std::max<std::int64_t>(0, kept + input[i]);
        if (u >= network_.threshold[i]) {
            spikes_.push_back(static_cast<std::int32_t>(i));
            potential_[i] = 0;
            refractory_[i] = network_.refractory[i];
        } else {
            potential_[i] = static_cast<std::int32_t>(u);
        }
    }
    std::fill_n(input, count, 0);

    for (const std::int32_t spike : spikes_) {
        const auto from = static_cast<std::size_t>(spike);
        for (std::size_t k = network_.firstSynapse[from]; k < network_.firstSynapse[from + 1]; ++k) {
            std::size_t arrival = slot + static_cast<std::size_t>(network_.delay[k]);
            if (arrival >= slots_) arrival -= slots_;
            arriving_[arrival * count + static_cast<std::size_t>(network_.target[k])] +=
                network_.weight[k];
        }
    }
    ++time_;
}

}  // namespace hexaxon
