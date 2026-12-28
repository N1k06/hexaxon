#pragma once

// Shapes of the canvas, in grid steps. Pure functions: nothing here draws.

#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include "core/circuit.h"
#include "core/hex.h"

namespace hexaxon {

inline constexpr double kApothem = 0.35;
inline constexpr double kLaneOffset = 0.09;   // of two curves or bridges between the same neurons
inline constexpr double kBridgeHalfWidth = 0.173;
// More than this many, from a neuron to the same neighbour or to itself, are
// drawn as one with their number.
inline constexpr std::size_t kMaxParallel = 2;
// Distance halfway between curves that are more than two: room for the labels.
inline constexpr double kFanSpacing = 0.3;
inline constexpr double kArrowLength = 0.15;  // room left for the arrow or the bar

// A self-loop is an arc of a circle, clockwise from a side to the arrow on the
// next one. Its ends are closer to the vertex between them than the middle of
// the sides, by kLoopInset: more makes it smaller. The center, beyond the vertex, is where
// the arrow is perpendicular to its side; the arc is then always 240 degrees.
inline constexpr double kLoopInset = 0.05;
inline constexpr double kLoopCenter = (kApothem + kArrowLength / 2) * 2 * std::numbers::inv_sqrt3;
inline constexpr double kLoopSweep = 4 * std::numbers::pi / 3;
extern const double kLoopRadius;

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
// Point after a fraction of the length, not of the parameter.
Point pointAlong(const Curve& curve, double fraction);

struct SynapseShape {
    enum class Kind { Curve, Contact, Loop };

    std::size_t synapse = 0;  // index in circuit.synapses
    // All those drawn as one, by delay, the one above first; empty if alone.
    std::vector<std::size_t> merged;
    std::int32_t from = 0;    // indices in circuit.neurons
    std::int32_t to = 0;
    Kind kind = Kind::Curve;
    std::size_t lanes = 1;  // curves or bridges between the same two neurons, both ways
    double labelAt = 0.5;   // fraction of the path; neighbouring curves have different ones
    // A curve or loop stops kArrowLength before the target;
    // a contact goes from side to side. Of a loop only the ends count.
    Curve path;
    Point loopCenter;
    Point arrival;  // direction of arrival, unit vector
};

struct CircuitShape {
    std::vector<Point> centers;          // by neuron index
    std::vector<SynapseShape> synapses;  // in the order of the circuit; merged ones once
};

// Half of the width available to each of the bridges side by side.
double laneHalfWidth(std::size_t lanes);

CircuitShape shapeOf(const Circuit& circuit);

Point pointAlong(const SynapseShape& shape, double fraction);

// What lies under a point.
struct Hit {
    enum class Kind { Nothing, Body, Border, Synapse };

    Kind kind = Kind::Nothing;
    std::size_t index = 0;  // in circuit.neurons or circuit.synapses

    bool onNeuron() const { return kind == Kind::Body || kind == Kind::Border; }
};

// The outer half of a neuron is border, and so is a strip outside it.
inline constexpr double kBorderOutside = 0.08;

// The neuron under a point, or within `outside` from its sides.
Hit hitNeuron(const CircuitShape& shape, Point point, double outside);

// Neurons come before synapses, and these before the strip around a neuron.
// `tolerance` is the reach around a curve.
Hit hitTest(const CircuitShape& shape, Point point, double tolerance);

}  // namespace hexaxon
