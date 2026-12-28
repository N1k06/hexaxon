#include "core/circuit.h"

#include <map>
#include <set>
#include <tuple>
#include <unordered_set>
#include <utility>

namespace hexaxon {

namespace {

using Error = std::optional<std::string>;

Error checkRange(const std::string& element, const char* field, std::int32_t value,
                 std::int32_t min, std::int32_t max) {
    if (value >= min && value <= max) {
        return std::nullopt;
    }
    return element + ": " + field + " " + std::to_string(value) + " fuori intervallo (da " +
           std::to_string(min) + " a " + std::to_string(max) + ")";
}

Error checkFields(const Neuron& neuron) {
    const std::string name = "neurone " + std::to_string(neuron.id);
    if (neuron.id < 1) {
        return name + ": id deve essere positivo";
    }
    if (auto e = checkRange(name, "q", neuron.position.q, -kMaxCoordinate, kMaxCoordinate)) return e;
    if (auto e = checkRange(name, "r", neuron.position.r, -kMaxCoordinate, kMaxCoordinate)) return e;
    if (auto e = checkRange(name, "threshold", neuron.threshold, 1, kMaxThreshold)) return e;
    if (auto e = checkRange(name, "refractory", neuron.refractory, 0, kMaxRefractory)) return e;
    if (auto e = checkRange(name, "leak", neuron.leak, 0, neuron.threshold - 1)) return e;
    std::int32_t previous = -1;
    for (const std::int32_t time : neuron.stimulus) {
        if (time < 0) {
            return name + ": stimulus contiene un istante negativo (" + std::to_string(time) + ")";
        }
        if (time <= previous) {
            return name + ": stimulus deve essere in ordine crescente e senza doppioni (" +
                   std::to_string(time) + " dopo " + std::to_string(previous) + ")";
        }
        previous = time;
    }
    return std::nullopt;
}

}  // namespace

std::optional<std::string> findError(const Circuit& circuit) {
    std::unordered_set<std::int32_t> ids;
    std::map<std::pair<int, int>, std::int32_t> occupied;
    for (const Neuron& neuron : circuit.neurons) {
        if (auto e = checkFields(neuron)) return e;
        const std::string name = "neurone " + std::to_string(neuron.id);
        if (!ids.insert(neuron.id).second) {
            return name + ": id usato da più neuroni";
        }
        const Hex p = neuron.position;
        const auto [other, inserted] = occupied.try_emplace({p.q, p.r}, neuron.id);
        if (!inserted) {
            return name + ": posizione (" + std::to_string(p.q) + ", " + std::to_string(p.r) +
                   ") già occupata dal neurone " + std::to_string(other->second);
        }
    }

    std::set<std::tuple<std::int32_t, std::int32_t, std::int32_t>> used;
    for (const Synapse& synapse : circuit.synapses) {
        const std::string name =
            "sinapsi " + std::to_string(synapse.from) + " → " + std::to_string(synapse.to);
        for (const std::int32_t end : {synapse.from, synapse.to}) {
            if (!ids.contains(end)) {
                return name + ": il neurone " + std::to_string(end) + " non esiste";
            }
        }
        if (synapse.weight == 0) {
            return name + ": weight non può essere 0";
        }
        if (auto e = checkRange(name, "weight", synapse.weight, -kMaxWeight, kMaxWeight)) return e;
        if (auto e = checkRange(name, "delay", synapse.delay, 1, kMaxDelay)) return e;
        if (!used.insert({synapse.from, synapse.to, synapse.delay}).second) {
            return name + ": ne esiste già una con ritardo " + std::to_string(synapse.delay);
        }
    }
    return std::nullopt;
}

}  // namespace hexaxon
