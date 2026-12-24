#pragma once

#include "core/circuit.h"
#include "core/hex.h"

namespace hexaxon {

inline constexpr double kMinScale = 4;
inline constexpr double kMaxScale = 400;
inline constexpr double kDefaultScale = 78;

// What part of the plane is visible. Screen points are in logical pixels,
// relative to the center of the canvas.
struct Camera {
    Point center;                  // in grid steps
    double scale = kDefaultScale;  // pixels per grid step

    bool operator==(const Camera&) const = default;
};

Point toScreen(const Camera& camera, Point plane);
Point toPlane(const Camera& camera, Point screen);

Camera panned(const Camera& camera, Point pixels);
Camera zoomed(const Camera& camera, double factor, Point cursor);  // cursor stays on its point
Camera fitted(const Circuit& circuit, Point canvasSize);

}  // namespace hexaxon
