#pragma once

namespace hexaxon {

// Axial coordinates of a grid point.
struct Hex {
    int q = 0;
    int r = 0;

    bool operator==(const Hex&) const = default;
};

// Plane coordinates, in units of the grid step; y points down.
struct Point {
    double x = 0;
    double y = 0;

    bool operator==(const Point&) const = default;
};

Point toPlane(Hex hex);

}  // namespace hexaxon
