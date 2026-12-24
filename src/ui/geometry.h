#pragma once

// Shapes of the canvas, in grid steps. Pure functions: nothing here draws.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/circuit.h"
#include "core/hex.h"

namespace hexaxon {

inline constexpr double kApothem = 0.35;
inline constexpr double kLaneOffset = 0.09;   // of the two curves between the same neurons
inline constexpr double kBridgeHalfWidth = 0.173;
inline constexpr double kArrowLength = 0.15;  // room left for the arrow or the bar

// Side k of a neuron faces the neighbour at kNeighbours[k].
Point sideNormal(int side);

// Side of `from` closest to the direction of `to`. When two are equally close,
// the steeper one; between two equally steep, the right one.
int sideTowards(Hex from, Hex to);

// Hexagon with a vertex on top, clockwise from it.
std::array<Point, 6> hexagon(Point center, double apothem);

// Part of the hexagon below the level, for a level from 0 (bottom) to 1 (top).
std::vector<Point> filledPart(Point center, double apothem, double level);

using Curve = std::array<Point, 4>;  // cubic Bézier

Point pointOn(const Curve& curve, double t);
// Point after a fraction of the length, so that spikes move at constant speed.
Point pointAlong(const Curve& curve, double fraction);

struct SynapseShape {
    enum class Kind { Curve, Contact, Loop };

    std::size_t synapse = 0;  // index in circuit.synapses
    std::int32_t from = 0;    // indices in circuit.neurons
    std::int32_t to = 0;
    Kind kind = Kind::Curve;
    bool twoWay = false;  // the opposite synapse exists
    // Path of the spikes. A curve or loop stops kArrowLength before the target;
    // a contact goes from side to side.
    Curve path;
    Point arrival;  // direction of arrival, unit vector
};

struct CircuitShape {
    std::vector<Point> centers;          // by neuron index
    std::vector<SynapseShape> synapses;  // sorted by source
    // Synapses leaving neuron i are [firstSynapse[i], firstSynapse[i + 1]).
    std::vector<std::size_t> firstSynapse;
};

CircuitShape shapeOf(const Circuit& circuit);

// What lies under a point.
struct Hit {
    enum class Kind { Nothing, Body, Border, Synapse };

    Kind kind = Kind::Nothing;
    std::size_t index = 0;  // in circuit.neurons or circuit.synapses

    bool onNeuron() const { return kind == Kind::Body || kind == Kind::Border; }
};

// Neurons come before synapses. `tolerance` is the reach around a curve.
Hit hitTest(const CircuitShape& shape, Point point, double tolerance);

}  // namespace hexaxon
