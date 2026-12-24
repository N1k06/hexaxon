#pragma once

#include <cstdint>
#include <optional>

#include "app/state.h"
#include "ui/geometry.h"

struct ImFont;

namespace hexaxon {

struct UiState {
    ImFont* regular = nullptr;
    ImFont* bold = nullptr;

    // Geometry of the circuit at that revision.
    CircuitShape shape;
    std::optional<std::uint64_t> shapeRevision;
};

// Loads the fonts and sets the colors. Call once, after creating the ImGui context.
void setUpUi(UiState& ui);

// Draws everything and queues what the user asked for.
void drawUi(const AppState& state, UiState& ui, ActionQueue& actions);

}  // namespace hexaxon
