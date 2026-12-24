#include "app/camera.h"

#include <doctest/doctest.h>

using namespace hexaxon;

namespace {

void checkNear(Point a, Point b) {
    CHECK(a.x == doctest::Approx(b.x));
    CHECK(a.y == doctest::Approx(b.y));
}

}  // namespace

TEST_CASE("screen and plane coordinates are inverse") {
    const Camera camera{{3, -2}, 50};
    checkNear(toScreen(camera, {3, -2}), {0, 0});
    checkNear(toScreen(camera, {4, -1}), {50, 50});
    checkNear(toPlane(camera, toScreen(camera, {7, 9})), {7, 9});
}

TEST_CASE("panning moves the drawing with the mouse") {
    const Camera camera{{3, -2}, 50};
    checkNear(toScreen(panned(camera, {20, -30}), {3, -2}), {20, -30});
}

TEST_CASE("zooming keeps the point under the cursor") {
    const Camera camera{{3, -2}, 50};
    const Point cursor{120, -40};
    for (const double factor : {0.5, 1.2, 1e-9, 1e9}) {
        const Camera after = zoomed(camera, factor, cursor);
        checkNear(toPlane(after, cursor), toPlane(camera, cursor));
        CHECK(after.scale >= kMinScale);
        CHECK(after.scale <= kMaxScale);
    }
    CHECK(zoomed(camera, 1.2, cursor).scale == doctest::Approx(60));
}

TEST_CASE("fitting shows the whole circuit") {
    Circuit circuit;
    CHECK(fitted(circuit, {800, 600}) == Camera{});
    circuit.neurons = {{.id = 1, .position = {0, 0}}, {.id = 2, .position = {40, 10}}};
    const Camera camera = fitted(circuit, {800, 600});
    for (const Neuron& neuron : circuit.neurons) {
        const Point p = toScreen(camera, toPlane(neuron.position));
        CHECK(std::abs(p.x) < 400);
        CHECK(std::abs(p.y) < 300);
    }
    circuit.neurons.resize(1);
    CHECK(fitted(circuit, {800, 600}).scale <= 2 * kDefaultScale);
}
