// History, going back and explanations. Everything the session derives is
// compared with a plain simulator.
#include "app/session.h"

#include <doctest/doctest.h>

#include "app/state.h"
#include "core/hxn.h"

using namespace hexaxon;

namespace {

const std::filesystem::path kRoot = HEXAXON_SOURCE_DIR;

Network network(const std::string& file) {
    const ReadResult result = readHxn(kRoot / file);
    REQUIRE_MESSAGE(result.circuit, result.error);
    return compile(*result.circuit);
}

void run(Session& session, std::int64_t steps) {
    for (std::int64_t t = 0; t < steps; ++t) session.step();
}

void seek(Session& session, std::int64_t step) {
    session.goTo(step);
    while (session.seeking()) session.step();
}

struct Moment {
    std::vector<std::int32_t> spikes, potential, refractory;
    explicit Moment(const Session& s)
        : spikes(s.simulator().spikes()), potential(s.simulator().potential()),
          refractory(s.simulator().refractory()) {}
    bool operator==(const Moment&) const = default;
};

}  // namespace

TEST_CASE("trace and explanations agree with the simulator on random networks") {
    for (int k = 0; k < 12; ++k) {
        CAPTURE(k);
        const std::string name = k < 8 ? "random-" + std::to_string(k) : "parallel-" + std::to_string(k - 8);
        const Network net = network("tests/golden/" + name + ".hxn");
        const auto count = static_cast<std::int32_t>(net.size());
        constexpr std::int64_t kSteps = 250;  // more than two snapshots
        Session session(net);
        std::vector<Moment> moments;
        int explained = 0;
        for (std::int64_t t = 0; t < kSteps; ++t) {
            if (t % 37 == 5) session.pulse(static_cast<std::int32_t>(t) % count);
            session.step();
            moments.emplace_back(session);
            REQUIRE(session.spikesAt(t) == session.simulator().spikes());
            for (std::int32_t i = 0; i < count; ++i) {
                const auto cause = session.explain(i);
                const bool fired = std::ranges::binary_search(session.simulator().spikes(), i);
                REQUIRE(cause.has_value() == fired);
                if (!cause) continue;
                ++explained;
                // The terms add up, and to the value shown in the plot.
                REQUIRE(cause->total >= net.threshold[static_cast<std::size_t>(i)]);
                REQUIRE(session.trace(i, t, t).at(0).reached == cause->total);
                for (const Cause::Input& input : cause->inputs) {
                    REQUIRE(std::ranges::binary_search(session.spikesAt(input.sent), input.source));
                }
            }
        }
        CHECK(explained > 20);
        for (std::int32_t i = 0; i < count; ++i) {
            for (const std::int64_t first : {0, 99, 100, 170}) {
                const auto points = session.trace(i, first, kSteps - 1);
                REQUIRE(points.size() == static_cast<std::size_t>(kSteps - first));
                for (const TracePoint& p : points) {
                    const Moment& m = moments[static_cast<std::size_t>(p.step)];
                    REQUIRE(p.spike == std::ranges::binary_search(m.spikes, i));
                    if (!p.spike) REQUIRE(p.reached == m.potential[static_cast<std::size_t>(i)]);
                }
            }
        }
        // Any step can be visited again, in any order.
        for (const std::int64_t t : {200, 3, 0, 249, 120, 121, 42}) {
            seek(session, t);
            REQUIRE(session.lastStep() == t);
            REQUIRE(Moment(session) == moments[static_cast<std::size_t>(t)]);
            REQUIRE(session.known() == kSteps);
        }
    }
}

TEST_CASE("an impulse in the past replaces the future, impulses included") {
    Circuit c;
    c.neurons = {{.id = 1}, {.id = 2, .position = {3, 0}}};
    Session session(compile(c));
    run(session, 5);
    session.pulse(0);  // t = 5
    run(session, 5);
    const std::vector<std::int32_t> first = {0};
    const std::vector<std::int32_t> second = {1};
    CHECK(session.spikesAt(5) == first);

    seek(session, 1);
    CHECK(session.known() == 10);
    session.pulse(1);  // t = 2
    CHECK(session.known() == 2);
    run(session, 8);
    CHECK(session.spikesAt(2) == second);
    CHECK(session.spikesAt(5).empty());

    // The same impulse again changes nothing.
    seek(session, 1);
    session.pulse(1);
    CHECK(session.known() == 10);
    seek(session, 2);
    REQUIRE(session.explain(1));
    CHECK(session.explain(1)->impulse);
}

TEST_CASE("only the last 10,000 steps are kept, and all of them can be used") {
    Session session(network("examples/rule110.hxn"));
    run(session, 25'000);
    CHECK(session.known() == 25'000);
    CHECK(session.firstKnown() == 15'000);
    const auto points = session.trace(30, 15'000, 15'200);
    REQUIRE(points.size() == 201);
    CHECK(points.front().step == 15'000);

    Session other(network("examples/rule110.hxn"));
    run(other, 15'101);
    CHECK(points[100].reached == other.trace(30, 15'100, 15'100).at(0).reached);
    seek(session, 15'100);
    CHECK(Moment(session) == Moment(other));
    CHECK(session.known() == 25'000);
}

TEST_CASE("the reason of a spike in the detector") {
    Session session(network("examples/detector.hxn"));
    seek(session, 11);
    // end (index 2) has threshold 10: 9 left and one spike of osc.
    const auto cause = session.explain(2);
    REQUIRE(cause);
    CHECK(cause->kept == 9);
    CHECK(cause->total == 10);
    REQUIRE(cause->inputs.size() == 1);
    CHECK(cause->inputs[0].source == 1);
    CHECK(cause->inputs[0].weight == 1);
    CHECK(cause->inputs[0].sent == 10);
    CHECK_FALSE(session.explain(0));
    seek(session, 0);
    CHECK(session.explain(0)->stimulus);
}

TEST_CASE("going to a step pauses; reset and edits forget the raster") {
    AppState state;
    update(state, OpenFile{kRoot / "examples/ring.hxn"});
    for (int i = 0; i < 20; ++i) update(state, StepOnce{});
    update(state, Run{});
    update(state, GoToStep{7});
    CHECK_FALSE(state.running);
    CHECK(state.session.lastStep() == 7);
    CHECK(state.session.known() == 20);
    update(state, GoToStep{20});  // not known yet
    CHECK(state.session.lastStep() == 7);
    update(state, StepOnce{});
    CHECK(state.session.lastStep() == 8);
    CHECK(state.session.known() == 20);

    update(state, SelectNeuron{1, false});
    update(state, SetLabel{"x"});
    CHECK(state.session.known() == 20);
    update(state, SetThreshold{2});
    CHECK(state.session.known() == 0);
    update(state, StepOnce{});
    update(state, Reset{});
    CHECK(state.session.known() == 0);
}

TEST_CASE("a distant step is reached over several frames, without freezing") {
    AppState state;
    update(state, OpenFile{kRoot / "examples/rule110.hxn"});
    run(state.session, 300'000);
    const Moment end(state.session);
    update(state, GoToStep{299'999 - 1});
    int frames = 0;
    while (state.session.seeking()) {
        tick(state, 0.016);
        REQUIRE(++frames < 100'000);
    }
    CHECK(state.session.lastStep() == 299'998);
    update(state, StepOnce{});
    CHECK(Moment(state.session) == end);
}

TEST_CASE("observed neurons") {
    AppState state;
    state.circuit.neurons = {{.id = 1, .position = {0, 0}, .label = "a"},
                             {.id = 2, .position = {3, 0}},
                             {.id = 3, .position = {6, 0}, .label = "c"}};
    using Indices = std::vector<std::int32_t>;
    CHECK(observed(state) == Indices{0, 2});
    state.selection.neurons = {1};
    CHECK(observed(state) == Indices{0, 2});
    state.selection.neurons = {2};
    CHECK(observed(state) == Indices{0, 1, 2});
    state.selection.neurons = {1, 2};
    CHECK(observed(state) == Indices{0, 1});
}
