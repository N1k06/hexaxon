#include "app/edit.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <unordered_map>
#include <utility>

namespace hexaxon {

namespace {

bool areNeighbours(Hex a, Hex b) {
    return std::ranges::any_of(kNeighbours, [&](Hex n) { return a + n == b; });
}

void connectContacts(const Circuit& before, Circuit& after) {
    const auto contacts = newContacts(before, after);
    after.synapses.insert(after.synapses.end(), contacts.begin(), contacts.end());
}

}  // namespace

std::vector<Synapse> newContacts(const Circuit& before, const Circuit& after) {
    std::unordered_map<std::int32_t, Hex> oldPosition;
    for (const Neuron& neuron : before.neurons) oldPosition[neuron.id] = neuron.position;
    std::map<std::pair<int, int>, std::int32_t> occupied;
    std::vector<const Neuron*> changed;
    for (const Neuron& neuron : after.neurons) {
        occupied[{neuron.position.q, neuron.position.r}] = neuron.id;
        const auto old = oldPosition.find(neuron.id);
        if (old == oldPosition.end() || old->second != neuron.position) changed.push_back(&neuron);
    }
    if (changed.empty()) return {};

    std::set<SynapseEnds> linked;
    for (const Synapse& s : after.synapses) linked.insert({s.from, s.to});

    std::vector<Synapse> contacts;
    for (const Neuron* neuron : changed) {
        for (const Hex offset : kNeighbours) {
            const Hex position = neuron->position + offset;
            const auto other = occupied.find({position.q, position.r});
            if (other == occupied.end()) continue;
            const std::int32_t a = neuron->id;
            const std::int32_t b = other->second;
            if (linked.contains({a, b}) || linked.contains({b, a})) continue;
            const auto oldA = oldPosition.find(a);
            const auto oldB = oldPosition.find(b);
            if (oldA != oldPosition.end() && oldB != oldPosition.end() &&
                areNeighbours(oldA->second, oldB->second)) {
                continue;
            }
            const bool forward = contactFlows(neuron->position, position);
            const SynapseEnds ends = forward ? SynapseEnds{a, b} : SynapseEnds{b, a};
            contacts.push_back({ends.from, ends.to, 1, 1});
            linked.insert(ends);  // both neurons may have moved
        }
    }
    return contacts;
}

Circuit withNeuron(const Circuit& circuit, std::int32_t id, Hex position, bool connect) {
    Circuit after = circuit;
    Neuron neuron;
    neuron.id = id;
    neuron.position = position;
    after.neurons.push_back(neuron);
    if (connect) connectContacts(circuit, after);
    return after;
}

Circuit withMove(const Circuit& circuit, const Selection& selection, Hex offset, bool connect) {
    Circuit after = circuit;
    for (Neuron& neuron : after.neurons) {
        if (selection.neurons.contains(neuron.id)) neuron.position = neuron.position + offset;
    }
    if (connect) connectContacts(circuit, after);
    return after;
}

Circuit without(const Circuit& circuit, const Selection& selection) {
    Circuit after = circuit;
    std::erase_if(after.neurons, [&](const Neuron& n) { return selection.neurons.contains(n.id); });
    std::erase_if(after.synapses, [&](const Synapse& s) {
        return selection.synapses.contains({s.from, s.to}) || selection.neurons.contains(s.from) ||
               selection.neurons.contains(s.to);
    });
    return after;
}

Circuit withReversed(const Circuit& circuit, const Selection& selection) {
    Circuit after = circuit;
    for (Synapse& s : after.synapses) {
        if (selection.synapses.contains({s.from, s.to})) std::swap(s.from, s.to);
    }
    return after;
}

Selection restricted(const Selection& selection, const Circuit& circuit) {
    Selection left;
    for (const Neuron& n : circuit.neurons) {
        if (selection.neurons.contains(n.id)) left.neurons.insert(n.id);
    }
    for (const Synapse& s : circuit.synapses) {
        if (selection.synapses.contains({s.from, s.to})) left.synapses.insert({s.from, s.to});
    }
    return left;
}

std::optional<std::int32_t> parseInteger(std::string_view text) {
    const auto first = text.find_first_not_of(' ');
    if (first == std::string_view::npos) return std::nullopt;
    std::string digits(text.substr(first, text.find_last_not_of(' ') - first + 1));
    // The interface itself writes +3 and −3 (U+2212).
    if (digits.starts_with("−")) digits.replace(0, std::string_view("−").size(), "-");
    if (digits.starts_with("+") && !digits.starts_with("+-")) digits.erase(0, 1);
    std::int32_t value = 0;
    const char* end = digits.data() + digits.size();
    const auto [stop, error] = std::from_chars(digits.data(), end, value);
    if (error != std::errc{} || stop != end) return std::nullopt;
    return value;
}

std::optional<std::vector<std::int32_t>> parseTimes(std::string_view text) {
    std::vector<std::int32_t> times;
    std::size_t position = 0;
    while ((position = text.find_first_not_of(", ", position)) != std::string_view::npos) {
        const std::size_t end = std::min(text.find_first_of(", ", position), text.size());
        const auto time = parseInteger(text.substr(position, end - position));
        if (!time) return std::nullopt;
        times.push_back(*time);
        position = end;
    }
    std::sort(times.begin(), times.end());
    times.erase(std::unique(times.begin(), times.end()), times.end());
    return times;
}

std::string formatTimes(const std::vector<std::int32_t>& times) {
    std::string text;
    for (const std::int32_t time : times) {
        text += (text.empty() ? "" : ", ") + std::to_string(time);
    }
    return text;
}

}  // namespace hexaxon
