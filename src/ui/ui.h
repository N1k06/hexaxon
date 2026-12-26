#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "app/state.h"
#include "ui/geometry.h"

struct ImFont;

namespace hexaxon {

// What the mouse is doing on the canvas between press and release.
struct Gesture {
    enum class Kind { None, Press, Move, Connect, Area, Create, Place, Ignored };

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

    // Drawing mode: a click on a free point creates a neuron.
    bool drawing = false;

    Gesture gesture;
    // Circuit that would result from the gesture, kept until something changes.
    struct Preview {
        std::uint64_t revision = 0;
        Gesture::Kind kind = Gesture::Kind::None;
        Selection moving;
        std::optional<Circuit> piece;  // being placed
        Hex target;
        bool connect = false;
        Circuit circuit;
        CircuitShape shape;  // Move: of the circuit, without the contacts to be born
        bool valid = false;
    };
    std::optional<Preview> preview;

    // Set by main when running in a web page.
    bool browser = false;
    std::vector<std::filesystem::path> examples;
    bool pasteRequested = false;  // from the menu; a browser answers later

    // Search field over the canvas.
    bool finding = false;
    bool focusFind = false;
    std::string findText;

    // Raster: first step and row in view.
    std::int64_t rasterStep = 0;
    std::int64_t rasterFollowed = -1;  // last step the view has moved for
    int rasterRow = 0;
    std::int32_t rasterSelected = 0;  // last neuron whose row was brought into view

    std::string editedField;  // field of the inspector being typed, if any
    std::string editedText;
};

// Loads the fonts and sets the colors. Call once, after creating the ImGui context.
void setUpUi(UiState& ui);

// Draws everything and queues what the user asked for.
void drawUi(const AppState& state, UiState& ui, ActionQueue& actions);

}  // namespace hexaxon
