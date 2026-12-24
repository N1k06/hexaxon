#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "core/circuit.h"

namespace hexaxon {

// Undo and redo by whole copies of the circuit.
class History {
public:
    static constexpr std::size_t kLimit = 100;

    void record(Circuit before);  // before a change; forgets what could be redone

    // Exchange the current circuit with the previous or the next one.
    std::optional<Circuit> undo(const Circuit& current);
    std::optional<Circuit> redo(const Circuit& current);

    bool canUndo() const { return !past_.empty(); }
    bool canRedo() const { return !future_.empty(); }

private:
    std::vector<Circuit> past_;
    std::vector<Circuit> future_;
};

}  // namespace hexaxon
