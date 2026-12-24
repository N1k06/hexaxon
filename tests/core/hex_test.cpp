#include "core/hex.h"

#include <cmath>

#include <doctest/doctest.h>

using hexaxon::Hex;
using hexaxon::Point;
using hexaxon::toPlane;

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
