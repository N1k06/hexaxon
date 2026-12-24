#pragma once

#include <array>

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
Hex nearestHex(Point plane);

// The six neighbours of the origin, clockwise on screen from east: E, SE, SW, W, NW, NE.
inline constexpr std::array<Hex, 6> kNeighbours = {
    {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}}};

inline Hex operator+(Hex a, Hex b) {
    return {a.q + b.q, a.r + b.r};
}

// Default direction of a contact: left to right on a row, otherwise downwards.
// Whether it goes from a to b, for two neighbours.
bool contactFlows(Hex a, Hex b);

}  // namespace hexaxon
