#include "core/hex.h"

#include <cmath>
#include <numbers>

namespace hexaxon {

Point toPlane(Hex hex) {
    return {hex.q + hex.r / 2.0, hex.r * std::numbers::sqrt3 / 2.0};
}

Hex nearestHex(Point plane) {
    // Round in cube coordinates, then fix the one with the largest error.
    const double r = plane.y * 2 / std::numbers::sqrt3;
    const double q = plane.x - r / 2;
    const double s = -q - r;
    double rq = std::round(q);
    double rr = std::round(r);
    const double rs = std::round(s);
    const double dq = std::abs(rq - q);
    const double dr = std::abs(rr - r);
    const double ds = std::abs(rs - s);
    if (dq > dr && dq > ds) {
        rq = -rr - rs;
    } else if (dr > ds) {
        rr = -rq - rs;
    }
    return {static_cast<int>(rq), static_cast<int>(rr)};
}

bool contactFlows(Hex a, Hex b) {
    return a.r == b.r ? a.q < b.q : a.r < b.r;
}

}  // namespace hexaxon
