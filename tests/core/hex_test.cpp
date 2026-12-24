#include "core/hex.h"

#include <cmath>

#include <doctest/doctest.h>

using namespace hexaxon;

TEST_CASE("the origin maps to the origin") {
    const Point p = toPlane(Hex{0, 0});
    CHECK(p.x == 0.0);
    CHECK(p.y == 0.0);
}

TEST_CASE("q grows to the right, r grows down and half a step right") {
    const Point right = toPlane(Hex{1, 0});
    CHECK(right.x == doctest::Approx(1.0));
    CHECK(right.y == doctest::Approx(0.0));

    const Point down = toPlane(Hex{0, 1});
    CHECK(down.x == doctest::Approx(0.5));
    CHECK(down.y == doctest::Approx(std::sqrt(3.0) / 2.0));
}

TEST_CASE("the six neighbours are one step away") {
    const Hex center{-3, 5};
    const Point c = toPlane(center);
    const Hex offsets[] = {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}};
    for (const Hex offset : offsets) {
        const Point p = toPlane(Hex{center.q + offset.q, center.r + offset.r});
        CHECK(std::hypot(p.x - c.x, p.y - c.y) == doctest::Approx(1.0));
    }
}

TEST_CASE("the nearest grid point") {
    for (int q = -4; q <= 4; ++q) {
        for (int r = -4; r <= 4; ++r) {
            const Point p = toPlane(Hex{q, r});
            for (int k = 0; k < 12; ++k) {
                const double angle = k * 0.5236;
                CHECK(nearestHex({p.x + 0.49 * std::cos(angle), p.y + 0.49 * std::sin(angle)}) ==
                      Hex{q, r});
            }
        }
    }
}

TEST_CASE("contacts flow to the right and downwards") {
    const bool expected[] = {true, true, true, false, false, false};  // E, SE, SW, W, NW, NE
    for (std::size_t side = 0; side < 6; ++side) {
        const Hex a{3, -2};
        CHECK(contactFlows(a, a + kNeighbours[side]) == expected[side]);
        CHECK(contactFlows(a + kNeighbours[side], a) != expected[side]);
    }
}
