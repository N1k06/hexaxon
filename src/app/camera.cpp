#include "app/camera.h"

#include <algorithm>

namespace hexaxon {

Point toScreen(const Camera& camera, Point plane) {
    return {(plane.x - camera.center.x) * camera.scale, (plane.y - camera.center.y) * camera.scale};
}

Point toPlane(const Camera& camera, Point screen) {
    return {camera.center.x + screen.x / camera.scale, camera.center.y + screen.y / camera.scale};
}

Camera panned(const Camera& camera, Point pixels) {
    return {toPlane(camera, {-pixels.x, -pixels.y}), camera.scale};
}

Camera zoomed(const Camera& camera, double factor, Point cursor) {
    const Point fixed = toPlane(camera, cursor);
    const double scale = std::clamp(camera.scale * factor, kMinScale, kMaxScale);
    return {{fixed.x - cursor.x / scale, fixed.y - cursor.y / scale}, scale};
}

Camera fitted(const Circuit& circuit, Point canvasSize) {
    if (circuit.neurons.empty()) return {};
    Point min = toPlane(circuit.neurons.front().position);
    Point max = min;
    for (const Neuron& neuron : circuit.neurons) {
        const Point p = toPlane(neuron.position);
        min = {std::min(min.x, p.x), std::min(min.y, p.y)};
        max = {std::max(max.x, p.x), std::max(max.y, p.y)};
    }
    // One step of margin on every side leaves room for the self-loops.
    const double scale =
        std::min(canvasSize.x / (max.x - min.x + 2), canvasSize.y / (max.y - min.y + 2));
    return {{(min.x + max.x) / 2, (min.y + max.y) / 2},
            std::clamp(scale, kMinScale, 1.5 * kDefaultScale)};
}

}  // namespace hexaxon
