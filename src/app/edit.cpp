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

// ASCII and the accented letters of Latin-1, enough for Italian.
std::string lowerCase(std::string_view text) {
    std::string out(text);
    for (std::size_t i = 0; i < out.size(); ++i) {
        const auto c = static_cast<unsigned char>(out[i]);
        const bool accented = i > 0 && static_cast<unsigned char>(out[i - 1]) == 0xc3 &&
                              c >= 0x80 && c <= 0x9e && c != 0x97;  // not ×
        if ((c >= 'A' && c <= 'Z') || accented) out[i] = static_cast<char>(c + 0x20);
    }
    return out;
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

    std::set<std::pair<std::int32_t, std::int32_t>> linked;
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
            const auto [from, to] = std::minmax(a, b);  // ids grow with time
            contacts.push_back({from, to, 1, 1});
            linked.insert({from, to});  // both neurons may have moved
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
        return selection.synapses.contains(keyOf(s)) || selection.neurons.contains(s.from) ||
               selection.neurons.contains(s.to);
    });
    return after;
}

Circuit withReversed(const Circuit& circuit, const Selection& selection) {
    Circuit after = circuit;
    for (Synapse& s : after.synapses) {
        if (selection.synapses.contains(keyOf(s))) std::swap(s.from, s.to);
    }
    return after;
}

Circuit partOf(const Circuit& circuit, const Selection& selection) {
    Circuit part;
    for (const Neuron& n : circuit.neurons) {
        if (selection.neurons.contains(n.id)) part.neurons.push_back(n);
    }
    for (const Synapse& s : circuit.synapses) {
        if (selection.neurons.contains(s.from) && selection.neurons.contains(s.to)) {
            part.synapses.push_back(s);
        }
    }
    return part;
}

Circuit centered(Circuit piece) {
    if (piece.neurons.empty()) return piece;
    Point min = toPlane(piece.neurons.front().position);
    Point max = min;
    for (const Neuron& n : piece.neurons) {
        const Point p = toPlane(n.position);
        min = {std::min(min.x, p.x), std::min(min.y, p.y)};
        max = {std::max(max.x, p.x), std::max(max.y, p.y)};
    }
    const Hex middle = nearestHex({(min.x + max.x) / 2, (min.y + max.y) / 2});
    for (Neuron& n : piece.neurons) n.position = n.position + Hex{-middle.q, -middle.r};
    return piece;
}

Circuit withPiece(const Circuit& circuit, const Circuit& piece, std::int32_t firstId, Hex position,
                  bool connect) {
    Circuit after = circuit;
    std::unordered_map<std::int32_t, std::int32_t> newId;
    std::int32_t id = firstId;
    for (Neuron n : piece.neurons) {
        newId[n.id] = id;
        n.id = id++;
        n.position = n.position + position;
        after.neurons.push_back(std::move(n));
    }
    for (Synapse s : piece.synapses) {
        s.from = newId.at(s.from);
        s.to = newId.at(s.to);
        after.synapses.push_back(s);
    }
    if (connect) {
        for (const Synapse& s : newContacts(circuit, after)) {
            // Neighbours inside the piece were already so.
            if (s.from < firstId || s.to < firstId) after.synapses.push_back(s);
        }
    }
    return after;
}

const Neuron* findLabel(const Circuit& circuit, std::string_view text,
                        std::optional<std::int32_t> previous) {
    const std::string wanted = lowerCase(text);
    const auto& neurons = circuit.neurons;
    std::size_t start = 0;
    if (previous) {
        const auto it = std::ranges::find(neurons, *previous, &Neuron::id);
        if (it != neurons.end()) start = static_cast<std::size_t>(it - neurons.begin()) + 1;
    }
    for (std::size_t k = 0; k < neurons.size(); ++k) {
        const Neuron& n = neurons[(start + k) % neurons.size()];
        if (!n.label.empty() && lowerCase(n.label).find(wanted) != std::string::npos) return &n;
    }
    return nullptr;
}

Selection nextSelection(const Circuit& circuit, const Selection& selection, bool forward) {
    if (selection.neurons.size() + selection.synapses.size() != 1) return selection;
    const auto& [neurons, synapses] = circuit;
    const std::size_t count = neurons.size() + synapses.size();
    std::size_t current = 0;
    if (!selection.neurons.empty()) {
        const auto it = std::ranges::find(neurons, *selection.neurons.begin(), &Neuron::id);
        current = static_cast<std::size_t>(it - neurons.begin());
    } else {
        const auto it = std::ranges::find_if(synapses, [&](const Synapse& s) {
            return selection.synapses.contains(keyOf(s));
        });
        current = neurons.size() + static_cast<std::size_t>(it - synapses.begin());
    }
    const std::size_t next = (current + (forward ? 1 : count - 1)) % count;
    if (next < neurons.size()) return {{neurons[next].id}, {}};
    return {{}, {keyOf(synapses[next - neurons.size()])}};
}

Selection restricted(const Selection& selection, const Circuit& circuit) {
    Selection left;
    for (const Neuron& n : circuit.neurons) {
        if (selection.neurons.contains(n.id)) left.neurons.insert(n.id);
    }
    for (const Synapse& s : circuit.synapses) {
        if (selection.synapses.contains(keyOf(s))) left.synapses.insert(keyOf(s));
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
