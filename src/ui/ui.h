#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "app/state.h"
#include "ui/geometry.h"

struct ImFont;

namespace hexaxon {

// What the mouse is doing on the canvas between press and release.
struct Gesture {
    enum class Kind { None, Press, Move, Connect, Area, Create, Ignored };

    Kind kind = Kind::None;
    Hit hit;                // under the mouse when pressed
    Point start;            // where it was pressed, in grid steps
    bool leftHome = false;  // Connect: the mouse has been outside the source
};

struct UiState {
    ImFont* regular = nullptr;
    ImFont* bold = nullptr;

    // Geometry of the circuit at that revision.
    CircuitShape shape;
    std::optional<std::uint64_t> shapeRevision;

    Gesture gesture;
    // Circuit that would result from the gesture, kept until something changes.
    struct Preview {
        std::uint64_t revision = 0;
        Gesture::Kind kind = Gesture::Kind::None;
        Selection moving;
        Hex target;
        bool connect = false;
        Circuit circuit;
        bool valid = false;
    };
    std::optional<Preview> preview;

    std::string editedField;  // field of the inspector being typed, if any
    std::string editedText;
};

// Loads the fonts and sets the colors. Call once, after creating the ImGui context.
void setUpUi(UiState& ui);

// Draws everything and queues what the user asked for.
void drawUi(const AppState& state, UiState& ui, ActionQueue& actions);

}  // namespace hexaxon
