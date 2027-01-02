#pragma once

// Changes to a circuit, as pure functions. The result may be invalid: whoever
// applies it checks findError. The canvas uses them for its previews, so what
// is shown is what will happen.

#include <compare>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/circuit.h"

namespace hexaxon {

// Tells a synapse from all the others.
struct SynapseKey {
    std::int32_t from = 0;
    std::int32_t to = 0;
    std::int32_t delay = 1;

    auto operator<=>(const SynapseKey&) const = default;
};

inline SynapseKey keyOf(const Synapse& s) { return {s.from, s.to, s.delay}; }

struct Selection {
    std::set<std::int32_t> neurons;  // ids
    std::set<SynapseKey> synapses;

    bool empty() const { return neurons.empty() && synapses.empty(); }
    bool operator==(const Selection&) const = default;
};

// Synapses born from a gesture: between neurons that have become neighbours
// and have none. From the older neuron (smaller id) to the
// newer one, weight 1 and delay 1.
std::vector<Synapse> newContacts(const Circuit& before, const Circuit& after);

// New synapses are appended after the existing ones.
Circuit withNeuron(const Circuit& circuit, std::int32_t id, Hex position, bool connect);
Circuit withMove(const Circuit& circuit, const Selection& selection, Hex offset, bool connect);
// Without the selected elements and the synapses of the selected neurons.
Circuit without(const Circuit& circuit, const Selection& selection);
Circuit withReversed(const Circuit& circuit, const Selection& selection);

// The selected neurons with the synapses among them, as they are.
Circuit partOf(const Circuit& circuit, const Selection& selection);
// The same circuit with its middle at the origin, to be placed under the cursor.
Circuit centered(Circuit piece);
// Adds a piece with its origin at `position`; its neurons take the ids from
// `firstId` on. Its synapses are followed by the contacts with the circuit.
Circuit withPiece(const Circuit& circuit, const Circuit& piece, std::int32_t firstId, Hex position,
                  bool connect);

// The first neuron after `previous`, going round, whose label contains the
// text, upper or lower case. Without a previous one, from the beginning.
const Neuron* findLabel(const Circuit& circuit, std::string_view text,
                        std::optional<std::int32_t> previous);

// The element after or before the selected one: first the neurons, then the
// synapses, in the order of the circuit and going round. The same selection
// unless exactly one element is selected.
Selection nextSelection(const Circuit& circuit, const Selection& selection, bool forward);

// What is left of the selection in another circuit.
Selection restricted(const Selection& selection, const Circuit& circuit);

// Text typed in the inspector.
std::optional<std::int32_t> parseInteger(std::string_view text);
// Times separated by commas or spaces; sorted, without repetitions.
std::optional<std::vector<std::int32_t>> parseTimes(std::string_view text);
std::string formatTimes(const std::vector<std::int32_t>& times);

}  // namespace hexaxon
