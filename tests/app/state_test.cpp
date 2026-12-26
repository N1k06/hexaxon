#include "app/state.h"

#include <filesystem>

#include <doctest/doctest.h>

using namespace hexaxon;

namespace {

const std::filesystem::path kRoot = HEXAXON_SOURCE_DIR;

AppState opened(const char* file) {
    AppState state;
    update(state, OpenFile{kRoot / file});
    REQUIRE(state.message == "");
    return state;
}

}  // namespace

TEST_CASE("opening a file replaces the circuit and starts before t = 0") {
    AppState state = opened("examples/ring.hxn");
    CHECK(state.circuit.neurons.size() == 9);
    CHECK(state.path.filename() == "ring.hxn");
    CHECK(state.revision == 1);
    CHECK_FALSE(state.modified);
    CHECK_FALSE(state.running);
    CHECK(state.session.lastStep() == -1);

    update(state, Run{});
    update(state, StepOnce{});
    update(state, OpenFile{kRoot / "examples/fsm.hxn"});
    CHECK(state.circuit.neurons.size() == 6);
    CHECK(state.revision == 2);
    CHECK(state.session.lastStep() == -1);
}

TEST_CASE("a file that cannot be opened leaves everything as it was") {
    AppState state = opened("examples/ring.hxn");
    update(state, StepOnce{});
    const Circuit before = state.circuit;
    update(state, OpenFile{kRoot / "examples/missing.hxn"});
    CHECK(state.message.starts_with("missing.hxn: impossibile leggere"));
    CHECK(state.circuit == before);
    CHECK(state.path.filename() == "ring.hxn");
    CHECK(state.revision == 1);
    CHECK(state.session.lastStep() == 0);

    update(state, OpenFile{kRoot / "examples/fsm.hxn"});
    CHECK(state.message == "");
}

TEST_CASE("run, pause, step and reset") {
    AppState state = opened("examples/ring.hxn");
    tick(state, 1);
    CHECK(state.session.lastStep() == -1);

    update(state, Run{});
    tick(state, 0.35);  // 3.5 steps at 10 steps per second
    CHECK(state.session.lastStep() == 2);
    CHECK(state.pendingSteps == doctest::Approx(0.5));
    tick(state, 0.06);
    CHECK(state.session.lastStep() == 3);

    update(state, Pause{});
    CHECK(state.pendingSteps == 0);
    tick(state, 1);
    CHECK(state.session.lastStep() == 3);

    update(state, StepOnce{});
    CHECK(state.session.lastStep() == 4);

    update(state, Run{});
    update(state, StepOnce{});
    CHECK_FALSE(state.running);
    CHECK(state.session.lastStep() == 5);

    update(state, Reset{});
    CHECK_FALSE(state.running);
    CHECK(state.session.lastStep() == -1);
    CHECK(state.session.simulator().spikes().empty());
}

TEST_CASE("speed") {
    AppState state = opened("examples/ring.hxn");
    CHECK(state.speed == 10);
    update(state, SetSpeed{3});
    CHECK(state.speed == 10);
    CHECK(state.message == "velocità non prevista: 3");

    update(state, SetSpeed{100});
    update(state, Run{});
    tick(state, 0.105);
    CHECK(state.session.lastStep() == 9);

    update(state, SetSpeed{kMaximumSpeed});
    tick(state, 0.001);
    CHECK(state.session.lastStep() > 9);
    CHECK(state.pendingSteps == 0);
}

TEST_CASE("a long pause between frames does not freeze the program") {
    AppState state = opened("examples/ring.hxn");
    update(state, SetSpeed{1000});
    update(state, Run{});
    tick(state, 1e7);  // 10^10 steps due
    CHECK(state.pendingSteps < 1);
    CHECK(state.session.lastStep() < 500);  // half a second at most
}

TEST_CASE("the session remembers the spikes still travelling") {
    Circuit circuit;
    circuit.neurons = {{.id = 1, .stimulus = {0, 2}}, {.id = 2, .position = {4, 0}}};
    circuit.synapses = {{.from = 1, .to = 2, .delay = 3}};
    Session session(compile(circuit));
    CHECK(session.memory() == 3);
    CHECK(session.firedBefore(0).empty());
    const std::vector<std::int32_t> first = {0};
    const std::vector<std::int32_t> second = {1};
    for (int t = 0; t < 4; ++t) session.step();
    // t = 3: the spike of t = 0 has just arrived, the one of t = 2 travels.
    CHECK(session.firedBefore(0) == second);
    CHECK(session.firedBefore(1) == first);
    CHECK(session.firedBefore(2).empty());
    CHECK(session.firedBefore(3) == first);  // what has just arrived
    CHECK(session.firedBefore(4).empty());
}

TEST_CASE("a synapse carries a spike for as many steps as its delay") {
    Circuit circuit;
    circuit.neurons = {{.id = 1, .stimulus = {1, 2}}, {.id = 2, .position = {4, 0}}};
    circuit.synapses = {{.from = 1, .to = 2, .delay = 3}};
    Session session(compile(circuit));
    const auto carries = [&] { return session.sinceSpike()[0] < 3; };
    CHECK_FALSE(carries());
    session.step();  // t = 0
    CHECK_FALSE(carries());
    session.step();  // t = 1, first spike
    CHECK(session.sinceSpike()[0] == 0);
    CHECK(carries());
    session.step();  // t = 2, the last spike is the one that counts
    CHECK(session.sinceSpike()[0] == 0);
    for (int t = 3; t <= 4; ++t) {
        session.step();
        CHECK(carries());
    }
    session.step();  // t = 5, both have arrived
    CHECK_FALSE(carries());
    CHECK(session.sinceSpike()[1] == 0);
}

TEST_CASE("the circuit is fitted to every new size until the user moves the camera") {
    AppState state = opened("examples/rule110.hxn");
    CHECK(needsFit(state, {1280, 800}));
    update(state, FitCamera{{1280, 800}});
    CHECK_FALSE(needsFit(state, {1280, 800}));
    CHECK(needsFit(state, {712, 800}));  // a tiling window manager resized the window
    update(state, FitCamera{{712, 800}});
    CHECK(state.camera == fitted(state.circuit, {712, 800}));

    update(state, PanCamera{{5, 0}});
    CHECK_FALSE(needsFit(state, {1280, 800}));
    update(state, OpenFile{kRoot / "examples/fsm.hxn"});
    CHECK(needsFit(state, {712, 800}));
    update(state, ZoomCamera{2, {0, 0}});
    CHECK_FALSE(needsFit(state, {712, 800}));
}

TEST_CASE("the camera moves through actions") {
    AppState state;
    update(state, PanCamera{{78, 0}});
    CHECK(state.camera.center.x == doctest::Approx(-1));
    update(state, ZoomCamera{2, {0, 0}});
    CHECK(state.camera.scale == doctest::Approx(156));
}
