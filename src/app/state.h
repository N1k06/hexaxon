#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <variant>
#include <vector>

#include "app/camera.h"
#include "app/session.h"
#include "core/circuit.h"

namespace hexaxon {

inline constexpr int kMaximumSpeed = 0;  // as many steps as fit in a frame
inline constexpr std::array kSpeeds = {1, 2, 5, 10, 20, 50, 100, 1000, kMaximumSpeed};

struct AppState {
    Circuit circuit;
    std::uint64_t revision = 0;  // changes whenever the circuit does
    std::string fileName;
    std::string message;  // last error, in Italian; empty if none

    Session session{compile(Circuit{})};
    bool running = false;
    int speed = 10;           // steps per second, one of kSpeeds
    double pendingSteps = 0;  // part of the next step already elapsed, in [0, 1)

    Camera camera;
    bool autoFit = true;  // until the user moves the camera
    Point fittedSize;     // canvas size the camera was last fitted to
};

// What the user wants.
struct OpenFile { std::filesystem::path path; };
struct Run {};
struct Pause {};
struct StepOnce {};
struct Reset {};
struct SetSpeed { int stepsPerSecond; };
struct PanCamera { Point pixels; };
struct ZoomCamera { double factor; Point cursor; };
struct FitCamera { Point canvasSize; };

using Action = std::variant<OpenFile, Run, Pause, StepOnce, Reset, SetSpeed, PanCamera, ZoomCamera,
                            FitCamera>;
using ActionQueue = std::vector<Action>;

// The only function that changes the state on behalf of the user. An invalid
// action leaves everything as it was and sets a message.
void update(AppState& state, const Action& action);

// Whether the canvas, being this large, should send FitCamera.
bool needsFit(const AppState& state, Point canvasSize);

// Runs the steps due after `seconds`, for at most 8 ms.
void tick(AppState& state, double seconds);

}  // namespace hexaxon
