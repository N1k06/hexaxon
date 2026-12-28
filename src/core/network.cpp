#include "core/network.h"

#include <algorithm>
#include <tuple>
#include <unordered_map>

namespace hexaxon {

Network compile(const Circuit& circuit) {
    Network network;
    std::unordered_map<std::int32_t, std::int32_t> indexOf;
    for (const Neuron& neuron : circuit.neurons) {
        const auto index = static_cast<std::int32_t>(network.size());
        indexOf[neuron.id] = index;
        network.threshold.push_back(neuron.threshold);
        network.refractory.push_back(neuron.refractory);
        network.leak.push_back(neuron.leak);
        for (const std::int32_t time : neuron.stimulus) {
            network.stimulus.push_back({time, index});
        }
    }
    std::sort(network.stimulus.begin(), network.stimulus.end());

    // Same synapses, with indices in place of ids.
    std::vector<Synapse> synapses = circuit.synapses;
    for (Synapse& synapse : synapses) {
        synapse.from = indexOf.at(synapse.from);
        synapse.to = indexOf.at(synapse.to);
    }
    std::sort(synapses.begin(), synapses.end(), [](const Synapse& a, const Synapse& b) {
        return std::tie(a.from, a.to, a.delay) < std::tie(b.from, b.to, b.delay);
    });

    network.firstSynapse.assign(network.size() + 1, 0);
    for (const Synapse& synapse : synapses) {
        ++network.firstSynapse[static_cast<std::size_t>(synapse.from) + 1];
        network.target.push_back(synapse.to);
        network.weight.push_back(synapse.weight);
        network.delay.push_back(synapse.delay);
    }
    for (std::size_t i = 0; i < network.size(); ++i) {
        network.firstSynapse[i + 1] += network.firstSynapse[i];
    }
    return network;
}

}  // namespace hexaxon
