#include "ui/geometry.h"

#include <cmath>
#include <numbers>

#include <doctest/doctest.h>

#include "core/hxn.h"

using namespace hexaxon;

namespace {

enum Side { E, SE, SW, W, NW, NE };

double distance(Point a, Point b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}

const SynapseShape& find(const Circuit& c, const CircuitShape& shape, int from, int to) {
    for (const SynapseShape& s : shape.synapses) {
        if (c.synapses[s.synapse].from == from && c.synapses[s.synapse].to == to) return s;
    }
    FAIL("no such synapse");
    return shape.synapses.front();
}

Point portOf(Point center, Side side) {
    const Point n = sideNormal(side);
    return {center.x + n.x * kApothem, center.y + n.y * kApothem};
}

}  // namespace

TEST_CASE("each side faces its neighbour") {
    for (int side = 0; side < 6; ++side) {
        const Hex n = kNeighbours[static_cast<std::size_t>(side)];
        CHECK(distance(sideNormal(side), toPlane(n)) == doctest::Approx(0));
        CHECK(sideTowards({5, -3}, {5 + n.q, -3 + n.r}) == side);
        CHECK(sideTowards({5, -3}, {5 + 7 * n.q, -3 + 7 * n.r}) == side);
    }
}

TEST_CASE("the side is the closest to the direction; ties go to the steeper, then the right one") {
    CHECK(sideTowards({0, 0}, {5, 1}) == E);
    CHECK(sideTowards({0, 0}, {1, 1}) == SE);    // 30 degrees down
    CHECK(sideTowards({0, 0}, {2, -1}) == NE);   // 30 degrees up
    CHECK(sideTowards({0, 0}, {-2, 1}) == SW);
    CHECK(sideTowards({0, 0}, {-1, -1}) == NW);
    CHECK(sideTowards({0, 0}, {-1, 2}) == SE);   // straight down
    CHECK(sideTowards({0, 0}, {1, -2}) == NE);   // straight up
    CHECK(sideTowards({-1'000'000, 1'000'000}, {1'000'000, 1'000'000}) == E);
}

TEST_CASE("the filled part follows the level") {
    CHECK(filledPart({0, 0}, 1, 1).size() >= 6);
    const auto half = filledPart({2, 3}, 1, 0.5);
    double top = 1e9;
    double bottom = -1e9;
    for (const Point p : half) {
        top = std::min(top, p.y);
        bottom = std::max(bottom, p.y);
    }
    CHECK(top == doctest::Approx(3));
    CHECK(bottom == doctest::Approx(3 + 2 / std::sqrt(3.0)));
}

TEST_CASE("spikes move at constant speed from end to end") {
    const Curve curve = {{{0, 0}, {0, 2}, {0, 2}, {4, 2}}};
    CHECK(distance(pointAlong(curve, 0), curve[0]) == doctest::Approx(0));
    CHECK(distance(pointAlong(curve, 1), curve[3]) == doctest::Approx(0));
    double shortest = 1e9;
    double longest = 0;
    for (int i = 0; i < 10; ++i) {
        const double d = distance(pointAlong(curve, i / 10.0), pointAlong(curve, (i + 1) / 10.0));
        shortest = std::min(shortest, d);
        longest = std::max(longest, d);
    }
    CHECK(longest < 1.1 * shortest);
}

TEST_CASE("contacts, curves and loops of the detector are drawn as in canvas.png") {
    const std::filesystem::path root = HEXAXON_SOURCE_DIR;
    const auto file = readHxn(root / "examples/detector.hxn");
    REQUIRE(file.circuit);
    const Circuit& c = *file.circuit;
    const CircuitShape shape = shapeOf(c);
    REQUIRE(shape.synapses.size() == c.synapses.size());
    const auto center = [&](int id) { return shape.centers[static_cast<std::size_t>(id - 1)]; };
    // ids: in 1, osc 2, end 3, ge 4, gt 5, isGe 6, isGt 7, out 8
    const auto starts = [&](int from, int to, Side side) {
        CHECK(distance(find(c, shape, from, to).path[0], portOf(center(from), side)) < 1e-9);
    };
    starts(1, 4, NE);
    starts(1, 5, SE);
    starts(1, 2, E);
    starts(6, 8, SE);
    const auto loops = [&](int id, Side side) {
        const Point start = find(c, shape, id, id).path[0];
        CHECK(distance(start, portOf(center(id), side)) == doctest::Approx(kLoopInset));
    };
    loops(2, NW);  // above
    loops(6, NW);
    loops(7, E);   // on the right: the sides above are taken
    CHECK(find(c, shape, 1, 2).kind == SynapseShape::Kind::Curve);
    CHECK(find(c, shape, 2, 2).kind == SynapseShape::Kind::Loop);

    const SynapseShape& forth = find(c, shape, 2, 3);
    const SynapseShape& back = find(c, shape, 3, 2);
    CHECK(forth.lanes == 2);
    CHECK(back.lanes == 2);
    CHECK(find(c, shape, 1, 2).lanes == 1);
    CHECK(forth.path[0].y == doctest::Approx(center(2).y + kLaneOffset));
    CHECK(back.path[0].y == doctest::Approx(center(2).y - kLaneOffset));
    CHECK(forth.path[3].y == doctest::Approx(forth.path[0].y));
}

TEST_CASE("neighbours with a synapse are contacts") {
    const std::filesystem::path root = HEXAXON_SOURCE_DIR;
    const auto file = readHxn(root / "examples/ring.hxn");
    REQUIRE(file.circuit);
    const CircuitShape shape = shapeOf(*file.circuit);
    for (const SynapseShape& s : shape.synapses) {
        CHECK(s.kind == SynapseShape::Kind::Contact);
        CHECK(distance(s.path[0], s.path[3]) == doctest::Approx(1 - 2 * kApothem));
    }
    CHECK(shape.synapses.size() == file.circuit->synapses.size());
}

TEST_CASE("up to two bridges each way are side by side, each keeping to its right") {
    Circuit c;
    c.neurons = {{.id = 1}, {.id = 2, .position = {1, 0}}};
    c.synapses = {{1, 2, 1, 2}, {1, 2, 1, 1}};
    CircuitShape shape = shapeOf(c);
    REQUIRE(shape.synapses.size() == 2);
    CHECK(shape.synapses[0].synapse == 0);
    CHECK(shape.synapses[0].path[0].y == doctest::Approx(kLaneOffset));  // by delay
    CHECK(shape.synapses[1].path[0].y == doctest::Approx(-kLaneOffset));

    c.synapses = {{1, 2, 1, 1}, {1, 2, 1, 2}, {2, 1, 1, 1}, {2, 1, 1, 2}};
    shape = shapeOf(c);
    REQUIRE(shape.synapses.size() == 4);
    const double width = 2 * laneHalfWidth(4);
    const double expected[] = {0.5, 1.5, -0.5, -1.5};
    for (std::size_t k = 0; k < 4; ++k) {
        const SynapseShape& s = shape.synapses[k];
        CHECK(s.lanes == 4);
        CHECK(s.merged.empty());
        CHECK(s.path[0].y == doctest::Approx(expected[k] * width));
        CHECK(s.path[3].y == doctest::Approx(s.path[0].y));
        CHECK(std::abs(s.path[0].y) + width / 2 <= kApothem * std::numbers::inv_sqrt3);  // within the side
        const Hit hit = hitTest(shape, {0.5, s.path[0].y}, 0.08);
        CHECK(hit.kind == Hit::Kind::Synapse);
        CHECK(hit.index == k);
    }
}

TEST_CASE("three or more bridges one way are one; the other way keeps its own") {
    Circuit c;
    c.neurons = {{.id = 1}, {.id = 2, .position = {1, 0}}};
    c.synapses = {{1, 2, 1, 5}, {1, 2, -1, 1}, {1, 2, 1, 3}};
    CircuitShape shape = shapeOf(c);
    REQUIRE(shape.synapses.size() == 1);
    CHECK(shape.synapses[0].merged == std::vector<std::size_t>{1, 2, 0});  // by delay
    CHECK(shape.synapses[0].synapse == 1);
    CHECK(shape.synapses[0].lanes == 1);

    c.synapses.push_back({2, 1, 1, 1});
    c.synapses.push_back({2, 1, 1, 2});
    shape = shapeOf(c);
    REQUIRE(shape.synapses.size() == 3);
    for (const SynapseShape& s : shape.synapses) {
        CHECK(s.lanes == 3);
        CHECK(s.merged.size() == (s.from == 0 ? 3 : 0));
    }
}

TEST_CASE("curves between the same neurons are all drawn, apart from each other") {
    for (const Hex to : {Hex{4, 0}, Hex{1, 1}, Hex{-1, 2}, Hex{-3, 1}, Hex{2, -5}}) {
        CAPTURE(to.q);
        CAPTURE(to.r);
        Circuit c;
        c.neurons = {{.id = 1}, {.id = 2, .position = to}};
        c.synapses = {{1, 2, 1, 1}, {1, 2, 1, 2}, {1, 2, 1, 3}, {2, 1, 1, 1}, {2, 1, 1, 2}};
        const CircuitShape shape = shapeOf(c);
        REQUIRE(shape.synapses.size() == 5);
        for (std::size_t k = 0; k < 5; ++k) {
            const SynapseShape& s = shape.synapses[k];
            CHECK(s.kind == SynapseShape::Kind::Curve);
            CHECK(s.merged.empty());
            const Point middle = pointAlong(s, 0.5);
            const Hit hit = hitTest(shape, middle, 0.05);
            CHECK(hit.kind == Hit::Kind::Synapse);
            CHECK(hit.index == k);
            for (std::size_t j = 0; j < k; ++j) {
                const SynapseShape& other = shape.synapses[j];
                CHECK(distance(middle, pointAlong(other, 0.5)) > 0.15);
                CHECK(distance(pointAlong(s, s.labelAt), pointAlong(other, other.labelAt)) > 0.17);
            }
            // The tip of the arrow touches the neuron it reaches.
            const Point tip{s.path[3].x + s.arrival.x * kArrowLength, s.path[3].y + s.arrival.y * kArrowLength};
            const Point center = shape.centers[static_cast<std::size_t>(s.to)];
            const Hit reached = hitNeuron(shape, {tip.x + (center.x - tip.x) * 0.05, tip.y + (center.y - tip.y) * 0.05}, 0);
            CHECK(reached.kind == Hit::Kind::Border);
            CHECK(reached.index == static_cast<std::size_t>(s.to));
        }
    }
}

TEST_CASE("two loops are on different sides, even without free ones; three are one") {
    Circuit c;
    c.neurons = {{.id = 1}};
    c.synapses = {{1, 1, 1, 1}, {1, 1, 1, 2}};
    for (const bool crowded : {false, true}) {
        CAPTURE(crowded);
        if (crowded) {
            for (const Hex n : kNeighbours) {
                c.neurons.push_back({.id = static_cast<std::int32_t>(c.neurons.size()) + 1, .position = n});
            }
        }
        const CircuitShape shape = shapeOf(c);
        REQUIRE(shape.synapses.size() == 2);
        CHECK(distance(shape.synapses[0].loopCenter, shape.synapses[1].loopCenter) > 2 * kLoopRadius);
    }
    c.synapses.push_back({1, 1, 1, 9});
    const CircuitShape shape = shapeOf(c);
    REQUIRE(shape.synapses.size() == 1);
    CHECK(shape.synapses[0].merged.size() == 3);
}

TEST_CASE("what lies under a point") {
    Circuit c;
    c.neurons = {{.id = 1}, {.id = 2, .position = {1, 0}}, {.id = 3, .position = {5, 0}}};
    c.synapses = {{1, 2}, {2, 3}, {3, 3}};
    const CircuitShape shape = shapeOf(c);
    const auto hit = [&](double x, double y) { return hitTest(shape, {x, y}, 0.08); };
    CHECK(hit(0.1, 0.1).kind == Hit::Kind::Body);
    CHECK(hit(0.3, 0).kind == Hit::Kind::Border);
    CHECK(hit(1.1, 0).index == 1);
    CHECK(hit(0.5, 0.15).kind == Hit::Kind::Synapse);  // the whole bridge
    CHECK(hit(0.5, 0.15).index == 0);
    CHECK(hit(0.5, 0.3).kind == Hit::Kind::Nothing);
    CHECK(hit(3, 0.05).index == 1);
    CHECK(hit(3, 0.05).kind == Hit::Kind::Synapse);
    CHECK(hit(3, 0.12).kind == Hit::Kind::Nothing);
    CHECK(hit(4.58, 0).kind == Hit::Kind::Synapse);  // the arrow
    const Point loop = pointAlong(shape.synapses[2], 0.5);
    CHECK(hit(loop.x, loop.y).index == 2);
}

TEST_CASE("a loop is a circle whose arrow is perpendicular to the side") {
    Circuit c;
    c.neurons = {{.id = 1, .position = {2, 1}}};
    c.synapses = {{1, 1, 1, 1}};
    const CircuitShape shape = shapeOf(c);
    const SynapseShape& loop = shape.synapses[0];
    const Point center = shape.centers[0];
    REQUIRE(loop.kind == SynapseShape::Kind::Loop);
    CHECK(loop.loopCenter.x == doctest::Approx(center.x));  // above the neuron
    for (int i = 0; i <= 10; ++i) {
        const Point p = pointAlong(loop, i / 10.0);
        CHECK(distance(p, loop.loopCenter) == doctest::Approx(kLoopRadius));
        CHECK(distance(p, center) > kApothem - 1e-9);
        CHECK(hitTest(shape, p, 0.05).kind != Hit::Kind::Nothing);
    }
    const Point n = sideNormal(NE);
    CHECK(distance(loop.arrival, {-n.x, -n.y}) < 1e-9);
    const Point tip{loop.path[3].x + loop.arrival.x * kArrowLength,
                    loop.path[3].y + loop.arrival.y * kArrowLength};
    // Both ends touch their side, as far from the vertex.
    const Point top = hexagon(center, kApothem)[0];
    CHECK(distance(tip, portOf(center, NE)) == doctest::Approx(kLoopInset));
    CHECK(distance(loop.path[0], portOf(center, NW)) == doctest::Approx(kLoopInset));
    CHECK(distance(tip, top) == doctest::Approx(distance(loop.path[0], top)));
    CHECK(distance(tip, top) < distance(portOf(center, NE), top));
}
