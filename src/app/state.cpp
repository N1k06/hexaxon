#include "app/state.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

#include "core/hxn.h"

namespace hexaxon {

namespace {

void pause(AppState& state) {
    state.running = false;
    state.pendingSteps = 0;
}

void restart(AppState& state) {
    pause(state);
    state.session = Session(compile(state.circuit));
}

void apply(AppState& state, const OpenFile& action) {
    ReadResult file = readHxn(action.path);
    const std::string name = action.path.filename().string();
    if (!file.circuit) {
        state.message = name + ": " + file.error;
        return;
    }
    state.circuit = std::move(*file.circuit);
    ++state.revision;
    state.fileName = name;
    state.message.clear();
    state.autoFit = true;
    state.fittedSize = {};
    restart(state);
}

void apply(AppState& state, const Run&) { state.running = true; }

void apply(AppState& state, const Pause&) { pause(state); }

void apply(AppState& state, const StepOnce&) {
    pause(state);
    state.session.step();
}

void apply(AppState& state, const Reset&) { restart(state); }

void apply(AppState& state, const SetSpeed& action) {
    if (std::find(kSpeeds.begin(), kSpeeds.end(), action.stepsPerSecond) == kSpeeds.end()) {
        state.message = "velocità non prevista: " + std::to_string(action.stepsPerSecond);
        return;
    }
    state.speed = action.stepsPerSecond;
}

void apply(AppState& state, const PanCamera& action) {
    state.camera = panned(state.camera, action.pixels);
    state.autoFit = false;
}

void apply(AppState& state, const ZoomCamera& action) {
    state.camera = zoomed(state.camera, action.factor, action.cursor);
    state.autoFit = false;
}

void apply(AppState& state, const FitCamera& action) {
    state.camera = fitted(state.circuit, action.canvasSize);
    state.fittedSize = action.canvasSize;
}

}  // namespace

void update(AppState& state, const Action& action) {
    std::visit([&](const auto& a) { apply(state, a); }, action);
}

bool needsFit(const AppState& state, Point canvasSize) {
    return state.autoFit && state.fittedSize != canvasSize;
}

void tick(AppState& state, double seconds) {
    if (!state.running) return;

    using Clock = std::chrono::steady_clock;
    const auto deadline = Clock::now() + std::chrono::milliseconds(8);
    if (state.speed == kMaximumSpeed) {
        state.pendingSteps = 0;
        do {
            state.session.step();
        } while (Clock::now() < deadline);
        return;
    }
    state.pendingSteps += seconds * state.speed;
    while (state.pendingSteps >= 1) {
        state.session.step();
        state.pendingSteps -= 1;
        if (Clock::now() >= deadline) {
            // Too slow for this speed: drop the backlog instead of chasing it.
            state.pendingSteps -= std::floor(state.pendingSteps);
        }
    }
}

}  // namespace hexaxon
