#pragma once

// One function per panel, called by drawUi.

#include <string>

#include <imgui.h>

#include "ui/ui.h"

namespace hexaxon {

namespace color {
inline constexpr ImU32 kBackground = IM_COL32(0x14, 0x17, 0x1f, 0xff);
inline constexpr ImU32 kPanel = IM_COL32(0x1e, 0x22, 0x2c, 0xff);
inline constexpr ImU32 kButton = IM_COL32(0x32, 0x37, 0x46, 0xff);
inline constexpr ImU32 kActive = IM_COL32(0x35, 0x54, 0x80, 0xff);
inline constexpr ImU32 kText = IM_COL32(0xe8, 0xea, 0xf0, 0xff);
inline constexpr ImU32 kDimText = IM_COL32(0x8a, 0x92, 0xa3, 0xff);
inline constexpr ImU32 kError = IM_COL32(0x8c, 0x2f, 0x2f, 0xff);
inline constexpr ImU32 kGridDot = IM_COL32(0x5a, 0x63, 0x78, 0xff);
inline constexpr ImU32 kNeuron = IM_COL32(0x26, 0x2b, 0x38, 0xff);
inline constexpr ImU32 kFutureNeuron = IM_COL32(0x66, 0x72, 0x8e, 0xff);
inline constexpr ImU32 kOutline = IM_COL32(0x8a, 0x92, 0xa3, 0xff);
inline constexpr ImU32 kLevel = IM_COL32(0x7b, 0x6b, 0x3a, 0xff);
inline constexpr ImU32 kFired = IM_COL32(0xe6, 0xcf, 0x82, 0xff);
inline constexpr ImU32 kSpike = IM_COL32(0xff, 0xd2, 0x3f, 0xff);
inline constexpr ImU32 kDarkText = IM_COL32(0x14, 0x17, 0x1f, 0xff);
inline constexpr ImU32 kSelected = IM_COL32(0xff, 0xff, 0xff, 0xff);
inline constexpr ImU32 kInvalid = IM_COL32(0xe0, 0x4f, 0x4f, 0xff);
inline constexpr ImU32 kExcites = IM_COL32(0x4d, 0xa3, 0xff, 0xff);
inline constexpr ImU32 kExcitesLit = IM_COL32(0xd8, 0xec, 0xff, 0xff);
inline constexpr ImU32 kInhibits = IM_COL32(0xff, 0x7a, 0x33, 0xff);
inline constexpr ImU32 kInhibitsLit = IM_COL32(0xff, 0xde, 0xcc, 0xff);
inline constexpr ImU32 kMixed = IM_COL32(0xa9, 0xb0, 0xc0, 0xff);  // both kinds, drawn as one
inline constexpr ImU32 kMixedLit = IM_COL32(0xee, 0xf0, 0xf5, 0xff);
}  // namespace color

ImU32 withAlpha(ImU32 color, double alpha);

inline constexpr float kToolbarHeight = 48;
inline constexpr float kSeparator = 2;

// Ring inside a neuron with a manual impulse at the next step, in grid steps.
inline constexpr double kRingApothem = kApothem - 0.055;

// Panels are drawn at the current ImGui cursor of a window that never moves.
void drawToolbar(const AppState& state, UiState& ui, ActionQueue& actions);
void drawCanvas(const AppState& state, UiState& ui, ActionQueue& actions);
void drawRaster(const AppState& state, UiState& ui, ActionQueue& actions);
void drawInspector(const AppState& state, UiState& ui, ActionQueue& actions);

// The clipboard holds text in .hxn format, so it works between two windows.
void copySelection(const AppState& state);
Paste pasteFromClipboard();
void openFind(UiState& ui);

// What a click on the canvas does now, shown in its corner.
struct Mode {
    const char* name;
    const char* hint;
};
Mode currentMode(const AppState& state, const UiState& ui);

struct View;
// Reads the mouse over the canvas, which must be the last ImGui item.
void handleGestures(const AppState& state, UiState& ui, const View& view, ActionQueue& actions);
// Geometry to draw: while neurons are dragged, they and their synapses are
// already where they would go.
const CircuitShape& shapeToDraw(const AppState& state, UiState& ui, const View& view);
// What the gesture in progress would do.
void drawGesture(const AppState& state, UiState& ui, const View& view, ImDrawList& drawList);

// Canvas area on screen, with the camera that looks at it.
struct View {
    const Camera& camera;
    ImVec2 min;
    ImVec2 max;

    ImVec2 toScreen(Point plane) const {
        const Point p = hexaxon::toScreen(camera, plane);
        return {(min.x + max.x) / 2 + static_cast<float>(p.x),
                (min.y + max.y) / 2 + static_cast<float>(p.y)};
    }
    Point fromCenter(ImVec2 screen) const {
        return {screen.x - (min.x + max.x) / 2, screen.y - (min.y + max.y) / 2};
    }
    float pixels(double steps) const { return static_cast<float>(steps * camera.scale); }
};

// Label of a neuron, or its id if it has none.
std::string displayName(const Neuron& neuron);

// A number with its sign: +3 or −3.
std::string signedText(std::int64_t number);

// Reach of the mouse around a curve.
inline constexpr double kPickDistance = 6;  // pixels

// Synapses, neurons and spikes.
void drawCircuit(const AppState& state, const UiState& ui, const CircuitShape& shape, const View& view,
                 ImDrawList& drawList);

// 0 when the scale is at most `gone`, 1 when it is at least `full`.
double visibility(double scale, double gone, double full);

}  // namespace hexaxon
