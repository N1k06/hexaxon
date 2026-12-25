#include "ui/geometry.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>
#include <unordered_map>

namespace hexaxon {

const double kLoopRadius = std::hypot(kArrowLength / 2, kLoopCenter / 2 - kLoopInset);

namespace {

Point plus(Point a, Point b, double factor = 1) {
    return {a.x + b.x * factor, a.y + b.y * factor};
}

double distance(Point a, Point b) {
    return std::hypot(b.x - a.x, b.y - a.y);
}

std::uint64_t key(std::int32_t a, std::int32_t b) {
    return (std::uint64_t{static_cast<std::uint32_t>(a)} << 32) | static_cast<std::uint32_t>(b);
}

// Curve leaving side `out` of a neuron and entering side `in` of another.
Curve connect(Point from, int out, Point to, int in, double lane, double gap) {
    const Point n0 = sideNormal(out);
    const Point n1 = sideNormal(in);
    // Both ends move to the right of the direction of travel.
    const Point p0 = plus(plus(from, n0, kApothem), {-n0.y, n0.x}, lane);
    const Point p3 = plus(plus(to, n1, kApothem + gap), {n1.y, -n1.x}, lane);
    const double reach = 0.4 * distance(p0, p3);
    return {p0, plus(p0, n0, reach), plus(p3, n1, reach), p3};
}

double distanceToSegment(Point a, Point b, Point p) {
    const Point d{b.x - a.x, b.y - a.y};
    const double length2 = d.x * d.x + d.y * d.y;
    const double t =
        length2 > 0 ? std::clamp(((p.x - a.x) * d.x + (p.y - a.y) * d.y) / length2, 0.0, 1.0) : 0;
    return distance(plus(a, d, t), p);
}

double distanceToCurve(const SynapseShape& shape, Point p) {
    constexpr int kSegments = 24;
    // The arrow continues the path of curves and loops.
    const double arrow = shape.kind == SynapseShape::Kind::Contact ? 0 : kArrowLength;
    double best = distanceToSegment(shape.path[3], plus(shape.path[3], shape.arrival, arrow), p);
    Point previous = shape.path[0];
    for (int i = 1; i <= kSegments; ++i) {
        const double t = static_cast<double>(i) / kSegments;
        const bool loop = shape.kind == SynapseShape::Kind::Loop;
        const Point next = loop ? pointAlong(shape, t) : pointOn(shape.path, t);
        best = std::min(best, distanceToSegment(previous, next, p));
        previous = next;
    }
    return best;
}

// First of two adjacent free sides, clockwise from the top; the top if there are none.
int loopSide(unsigned usedSides) {
    for (int k = 0; k < 6; ++k) {
        const int side = (4 + k) % 6;
        if (!(usedSides & (1u << side)) && !(usedSides & (1u << ((side + 1) % 6)))) return side;
    }
    return 4;
}

}  // namespace

Point sideNormal(int side) {
    const double angle = side * std::numbers::pi / 3;
    return {std::cos(angle), std::sin(angle)};
}

int sideTowards(Hex from, Hex to) {
    // Twice the dot product of axial vectors: exact, so ties are ties.
    const std::int64_t q = std::int64_t{to.q} - from.q;
    const std::int64_t r = std::int64_t{to.r} - from.r;
    constexpr std::array kPreference = {5, 1, 4, 2, 0, 3};  // NE, SE, NW, SW, E, W
    int best = kPreference[0];
    std::int64_t bestDot = INT64_MIN;
    for (const int side : kPreference) {
        const Hex n = kNeighbours[static_cast<std::size_t>(side)];
        const std::int64_t dot = 2 * (q * n.q + r * n.r) + q * n.r + r * n.q;
        if (dot > bestDot) {
            best = side;
            bestDot = dot;
        }
    }
    return best;
}

std::array<Point, 6> hexagon(Point center, double apothem) {
    const double radius = apothem * 2 / std::numbers::sqrt3;
    return {{{center.x, center.y - radius},
             {center.x + apothem, center.y - radius / 2},
             {center.x + apothem, center.y + radius / 2},
             {center.x, center.y + radius},
             {center.x - apothem, center.y + radius / 2},
             {center.x - apothem, center.y - radius / 2}}};
}

std::vector<Point> filledPart(Point center, double apothem, double level) {
    const auto corners = hexagon(center, apothem);
    const double surface = corners[3].y - level * (corners[3].y - corners[0].y);
    std::vector<Point> part;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const Point a = corners[i];
        const Point b = corners[(i + 1) % corners.size()];
        if (a.y >= surface) part.push_back(a);
        if ((a.y < surface) != (b.y < surface)) {
            part.push_back({a.x + (b.x - a.x) * (surface - a.y) / (b.y - a.y), surface});
        }
    }
    return part;
}

Point pointOn(const Curve& c, double t) {
    const double s = 1 - t;
    const double w[] = {s * s * s, 3 * s * s * t, 3 * s * t * t, t * t * t};
    Point p;
    for (std::size_t i = 0; i < 4; ++i) p = plus(p, c[i], w[i]);
    return p;
}

Point pointAlong(const Curve& curve, double fraction) {
    constexpr int kSegments = 16;
    std::array<Point, kSegments + 1> points;
    std::array<double, kSegments + 1> lengths{};
    for (int i = 0; i <= kSegments; ++i) {
        const auto k = static_cast<std::size_t>(i);
        points[k] = pointOn(curve, static_cast<double>(i) / kSegments);
        if (i > 0) lengths[k] = lengths[k - 1] + distance(points[k - 1], points[k]);
    }
    const double target = std::clamp(fraction, 0.0, 1.0) * lengths.back();
    std::size_t k = 1;
    while (k < kSegments && lengths[k] < target) ++k;
    const double length = lengths[k] - lengths[k - 1];
    const double part = length > 0 ? (target - lengths[k - 1]) / length : 0;
    return plus(points[k - 1], {points[k].x - points[k - 1].x, points[k].y - points[k - 1].y}, part);
}

Point pointAlong(const SynapseShape& shape, double fraction) {
    if (shape.kind != SynapseShape::Kind::Loop) return pointAlong(shape.path, fraction);
    const Point c = shape.loopCenter;
    const Point d{shape.path[0].x - c.x, shape.path[0].y - c.y};
    const double angle = std::clamp(fraction, 0.0, 1.0) * kLoopSweep;
    const double cos = std::cos(angle);
    const double sin = std::sin(angle);
    return {c.x + d.x * cos - d.y * sin, c.y + d.x * sin + d.y * cos};
}

Hit hitNeuron(const CircuitShape& shape, Point point, double outside) {
    constexpr double kBodyPart = 0.5;  // of the apothem; the rest is border
    for (std::size_t i = 0; i < shape.centers.size(); ++i) {
        const Point c = shape.centers[i];
        if (distance(c, point) > 2 * kApothem) continue;
        double reach = 0;
        for (int side = 0; side < 6; ++side) {
            const Point n = sideNormal(side);
            reach = std::max(reach, (point.x - c.x) * n.x + (point.y - c.y) * n.y);
        }
        if (reach <= kBodyPart * kApothem) return {Hit::Kind::Body, i};
        if (reach <= kApothem + outside) return {Hit::Kind::Border, i};
    }
    return {};
}

Hit hitTest(const CircuitShape& shape, Point point, double tolerance) {
    if (const Hit hit = hitNeuron(shape, point, 0); hit.onNeuron()) return hit;

    Hit best;
    double bestDistance = INFINITY;
    for (const SynapseShape& s : shape.synapses) {
        double reach = tolerance;
        if (s.kind == SynapseShape::Kind::Contact) {
            reach = std::max(tolerance, s.twoWay ? kLaneOffset : kBridgeHalfWidth);
        }
        const auto [minX, maxX] = std::minmax({s.path[0].x, s.path[1].x, s.path[2].x, s.path[3].x});
        const auto [minY, maxY] = std::minmax({s.path[0].y, s.path[1].y, s.path[2].y, s.path[3].y});
        const double margin =
            reach + (s.kind == SynapseShape::Kind::Loop ? 2 * kLoopRadius : kArrowLength);
        if (point.x < minX - margin || point.x > maxX + margin || point.y < minY - margin ||
            point.y > maxY + margin) {
            continue;
        }
        const double d = distanceToCurve(s, point);
        if (d <= reach && d < bestDistance) {
            best = {Hit::Kind::Synapse, s.synapse};
            bestDistance = d;
        }
    }
    return best.kind == Hit::Kind::Nothing ? hitNeuron(shape, point, kBorderOutside) : best;
}

CircuitShape shapeOf(const Circuit& circuit) {
    CircuitShape shape;
    std::unordered_map<std::int32_t, std::int32_t> indexOf;
    std::unordered_map<std::uint64_t, std::int32_t> occupied;
    for (const Neuron& neuron : circuit.neurons) {
        const auto index = static_cast<std::int32_t>(shape.centers.size());
        indexOf[neuron.id] = index;
        occupied[key(neuron.position.q, neuron.position.r)] = index;
        shape.centers.push_back(toPlane(neuron.position));
    }

    // Sides taken by neighbours or by synapses: self-loops avoid them.
    std::vector<unsigned> usedSides(circuit.neurons.size(), 0);
    for (std::size_t i = 0; i < circuit.neurons.size(); ++i) {
        const Hex p = circuit.neurons[i].position;
        for (std::size_t side = 0; side < 6; ++side) {
            const Hex n = p + kNeighbours[side];
            if (occupied.contains(key(n.q, n.r))) usedSides[i] |= 1u << side;
        }
    }

    std::unordered_map<std::uint64_t, std::size_t> pairs;
    for (std::size_t k = 0; k < circuit.synapses.size(); ++k) {
        pairs[key(circuit.synapses[k].from, circuit.synapses[k].to)] = k;
    }

    shape.synapses.reserve(circuit.synapses.size());
    for (std::size_t k = 0; k < circuit.synapses.size(); ++k) {
        const Synapse& synapse = circuit.synapses[k];
        SynapseShape s;
        s.synapse = k;
        s.from = indexOf.at(synapse.from);
        s.to = indexOf.at(synapse.to);
        if (s.from == s.to) {
            s.kind = SynapseShape::Kind::Loop;
            shape.synapses.push_back(s);
            continue;
        }
        const auto from = static_cast<std::size_t>(s.from);
        const auto to = static_cast<std::size_t>(s.to);
        const Hex a = circuit.neurons[from].position;
        const Hex b = circuit.neurons[to].position;
        const int out = sideTowards(a, b);
        const int in = sideTowards(b, a);
        usedSides[from] |= 1u << out;
        usedSides[to] |= 1u << in;

        const bool adjacent = a + kNeighbours[static_cast<std::size_t>(out)] == b;
        s.kind = adjacent ? SynapseShape::Kind::Contact : SynapseShape::Kind::Curve;
        s.twoWay = pairs.contains(key(synapse.to, synapse.from));
        s.path = connect(shape.centers[from], out, shape.centers[to], in, s.twoWay ? kLaneOffset : 0,
                         adjacent ? 0 : kArrowLength);
        const Point n = sideNormal(in);
        s.arrival = {-n.x, -n.y};
        shape.synapses.push_back(s);
    }

    for (SynapseShape& s : shape.synapses) {
        if (s.kind != SynapseShape::Kind::Loop) continue;
        const auto i = static_cast<std::size_t>(s.from);
        const int out = loopSide(usedSides[i]);
        const int in = (out + 1) % 6;
        const Point center = shape.centers[i];
        const Point a = sideNormal(out);
        const Point b = sideNormal(in);
        s.loopCenter = plus(center, {a.x + b.x, a.y + b.y}, kLoopCenter * std::numbers::inv_sqrt3);
        s.path.fill(plus(plus(center, a, kApothem), {-a.y, a.x}, kLoopInset));
        s.path[3] = pointAlong(s, 1);
        s.arrival = {-b.x, -b.y};
    }

    std::stable_sort(shape.synapses.begin(), shape.synapses.end(),
                     [](const SynapseShape& a, const SynapseShape& b) { return a.from < b.from; });
    shape.firstSynapse.assign(circuit.neurons.size() + 1, 0);
    for (const SynapseShape& s : shape.synapses) {
        ++shape.firstSynapse[static_cast<std::size_t>(s.from) + 1];
    }
    for (std::size_t i = 0; i < circuit.neurons.size(); ++i) {
        shape.firstSynapse[i + 1] += shape.firstSynapse[i];
    }
    return shape;
}

}  // namespace hexaxon
