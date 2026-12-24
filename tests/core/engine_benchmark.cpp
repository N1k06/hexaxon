// Speed of the engine with 10,000 neurons and 100,000 synapses. Fails below
// 1,000 steps per second. Meaningful only in release.
#include <chrono>
#include <cstdio>
#include <random>
#include <set>

#include "core/simulator.h"

using namespace hexaxon;

namespace {

constexpr int kNeurons = 10'000;
constexpr int kSynapsesPerNeuron = 10;
constexpr int kSteps = 5'000;
constexpr double kRequired = 1'000;

Circuit makeCircuit(bool saturated) {
    std::mt19937 random(1);
    const auto below = [&](int n) { return static_cast<int>(random() % static_cast<unsigned>(n)); };
    Circuit c;
    for (int i = 1; i <= kNeurons; ++i) {
        Neuron n{.id = i, .position = {i, 0}};
        if (saturated || below(10) == 0) n.stimulus = {0};
        if (!saturated) {
            n.threshold = 2 + below(3);
            n.refractory = below(5);
        }
        c.neurons.push_back(n);
        std::set<int> targets;
        while (static_cast<int>(targets.size()) < kSynapsesPerNeuron) targets.insert(1 + below(kNeurons));
        for (const int to : targets) {
            const int weight = !saturated && below(5) == 0 ? -1 : 1;
            c.synapses.push_back({i, to, weight, 1 + below(20)});
        }
        if (saturated && !targets.contains(i)) c.synapses.back() = {i, i, 1, 1};
    }
    return c;
}

bool measure(const char* name, bool saturated) {
    const Circuit circuit = makeCircuit(saturated);
    if (const auto error = findError(circuit)) {
        std::printf("%s: %s\n", name, error->c_str());
        return false;
    }
    Simulator simulator(compile(circuit));
    std::size_t spikes = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int t = 0; t < kSteps; ++t) {
        simulator.step();
        spikes += simulator.spikes().size();
    }
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    const double speed = kSteps / elapsed.count();
    std::printf("%s: %zu neurons, %zu synapses, %.0f spikes/step, %.0f steps/s\n", name,
                circuit.neurons.size(), circuit.synapses.size(),
                static_cast<double>(spikes) / kSteps, speed);
    return speed >= kRequired;
}

}  // namespace

int main() {
    const bool mixed = measure("mixed activity", false);
    const bool worst = measure("every neuron at every step", true);
    return mixed && worst ? 0 : 1;
}
