#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "ui/panels.h"

namespace hexaxon {

namespace {

// Synapses are thin plain lines, without travelling spikes, when the scale is
// smaller than this or when more than this many are visible.
constexpr double kSimpleScale = 12;
constexpr std::size_t kDetailedSynapses = 5'000;
constexpr double kBarThickness = 0.06;

class CircuitView {
public:
    CircuitView(const AppState& state, const UiState& ui, const CircuitShape& shape, const View& view,
                ImDrawList& drawList)
        : state_(state), ui_(ui), shape_(shape), view_(view), draw_(drawList), scale_(view.camera.scale),
          textAlpha_(visibility(scale_, 26, 42)) {}

    void draw() {
        const Circuit& circuit = state_.circuit;
        std::vector<char> fired(circuit.neurons.size(), 0);
        for (const std::int32_t source : state_.session.firedBefore(0)) {
            const auto i = static_cast<std::size_t>(source);
            fired[i] = 1;
            // Halos stay below the synapses, not to hide their arrows.
            polygon(hexagon(shape_.centers[i], kApothem + 0.05), withAlpha(color::kSpike, 0.3));
        }
        std::vector<const SynapseShape*> visible;
        for (const SynapseShape& shape : shape_.synapses) {
            if (isVisible(shape.path)) visible.push_back(&shape);
        }
        simple_ = scale_ < kSimpleScale || visible.size() > kDetailedSynapses;
        const ImDrawListFlags flags = draw_.Flags;
        if (simple_) draw_.Flags &= ~ImDrawListFlags_AntiAliasedLines;
        for (const SynapseShape* shape : visible) {
            const Synapse& synapse = circuit.synapses[shape->synapse];
            if (simple_) {
                draw_.AddLine(view_.toScreen(shape->path[0]), view_.toScreen(shape->path[3]),
                              isSelected(synapse) ? color::kSelected : withAlpha(colorOf(synapse), 0.7),
                              0.5f);
            } else if (shape->kind == SynapseShape::Kind::Contact) {
                drawContact(*shape, synapse, isSelected(synapse));
            } else {
                drawCurve(*shape, synapse, isSelected(synapse));
            }
        }

        draw_.Flags = flags;
        for (std::size_t i = 0; i < circuit.neurons.size(); ++i) {
            const Point c = shape_.centers[i];
            if (isVisible({c, c, c, c})) drawNeuron(i, fired[i]);
        }
        drawSpikes();
        drawTooltip();
    }

private:
    static ImU32 colorOf(const Synapse& synapse) {
        return synapse.weight > 0 ? color::kExcites : color::kInhibits;
    }

    bool isSelected(const Synapse& synapse) const {
        return state_.selection.synapses.contains({synapse.from, synapse.to});
    }

    bool isVisible(const Curve& points) const {
        const float margin = view_.pixels(0.5);  // hexagons, arrows and halos
        ImVec2 min{FLT_MAX, FLT_MAX};
        ImVec2 max{-FLT_MAX, -FLT_MAX};
        for (const Point point : points) {
            const ImVec2 p = view_.toScreen(point);
            min = {std::min(min.x, p.x), std::min(min.y, p.y)};
            max = {std::max(max.x, p.x), std::max(max.y, p.y)};
        }
        return max.x + margin >= view_.min.x && min.x - margin <= view_.max.x &&
               max.y + margin >= view_.min.y && min.y - margin <= view_.max.y;
    }

    // Point at `along` steps in the direction and `right` steps to its right.
    ImVec2 at(Point origin, Point direction, double along, double right) const {
        return view_.toScreen({origin.x + direction.x * along - direction.y * right,
                               origin.y + direction.y * along + direction.x * right});
    }

    void box(Point origin, Point direction, double from, double to, double left, double right,
             ImU32 color) {
        draw_.AddQuadFilled(at(origin, direction, from, left), at(origin, direction, to, left),
                            at(origin, direction, to, right), at(origin, direction, from, right),
                            color);
    }

    void text(ImFont* font, double size, ImVec2 center, ImU32 color, const std::string& value) {
        const float pixels = std::round(view_.pixels(size));
        if (pixels < 1) return;
        const ImVec2 extent = font->CalcTextSizeA(pixels, FLT_MAX, 0, value.c_str());
        draw_.AddText(font, pixels, {center.x - extent.x / 2, center.y - extent.y / 2},
                      withAlpha(color, textAlpha_), value.c_str());
    }

    static std::string weightText(const Synapse& synapse) {
        if (std::abs(synapse.weight) == 1) return "";
        return (synapse.weight > 0 ? "+" : "−") + std::to_string(std::abs(synapse.weight));
    }

    static std::string delayText(const Synapse& synapse) {
        return synapse.delay == 1 ? "" : "d" + std::to_string(synapse.delay);
    }

    void drawCurve(const SynapseShape& shape, const Synapse& synapse, bool selected) {
        const ImU32 color = colorOf(synapse);
        const float thickness = std::clamp(view_.pixels(0.032), 1.0f, 5.0f);
        const Point end = shape.path[3];
        const double tip = kArrowLength - 0.01;
        const auto line = [&](ImU32 ink, float width) {
            ImVec2 p[4];
            for (std::size_t i = 0; i < 4; ++i) p[i] = view_.toScreen(shape.path[i]);
            if (shape.kind != SynapseShape::Kind::Loop) {
                draw_.AddBezierCubic(p[0], p[1], p[2], p[3], ink, width);
                return;
            }
            const double start = std::atan2(shape.path[0].y - shape.loopCenter.y,
                                            shape.path[0].x - shape.loopCenter.x);
            draw_.PathArcTo(view_.toScreen(shape.loopCenter), view_.pixels(kLoopRadius),
                            static_cast<float>(start), static_cast<float>(start + kLoopSweep));
            draw_.PathStroke(ink, width);
        };
        if (selected) {
            const ImU32 glow = withAlpha(color::kSelected, 0.55);
            line(glow, thickness + 6);
            draw_.AddLine(view_.toScreen(end), at(end, shape.arrival, tip, 0), glow, thickness + 6);
        }
        line(color, thickness);
        if (synapse.weight > 0) {
            draw_.AddTriangleFilled(at(end, shape.arrival, 0, -0.085), at(end, shape.arrival, tip, 0),
                                    at(end, shape.arrival, 0, 0.085), color);
        } else {
            draw_.AddLine(view_.toScreen(end), at(end, shape.arrival, tip - kBarThickness, 0), color, thickness);
            box(end, shape.arrival, tip - kBarThickness, tip, -0.1, 0.1, color);
        }

        std::string label = weightText(synapse);
        const std::string delay = delayText(synapse);
        if (!label.empty() && !delay.empty()) label += " ";
        label += delay;
        if (label.empty() || textAlpha_ == 0) return;
        // The label interrupts the line, but stays outside a loop.
        ImVec2 middle = view_.toScreen(pointAlong(shape, shape.twoWay ? 0.38 : 0.5));
        const float pixels = std::round(view_.pixels(0.17));
        const ImVec2 extent = ui_.bold->CalcTextSizeA(pixels, FLT_MAX, 0, label.c_str());
        const ImVec2 half{extent.x / 2 + view_.pixels(0.04), extent.y / 2};
        if (shape.kind == SynapseShape::Kind::Loop) {
            const Point c = shape_.centers[static_cast<std::size_t>(shape.from)];
            const Point out{(shape.loopCenter.x - c.x) / kLoopCenter, (shape.loopCenter.y - c.y) / kLoopCenter};
            middle = at(shape.loopCenter, out, kLoopRadius + 0.03, 0);
            middle.x += static_cast<float>(out.x) * half.x;
            middle.y += static_cast<float>(out.y) * half.y;
        }
        draw_.AddRectFilled({middle.x - half.x, middle.y - half.y},
                            {middle.x + half.x, middle.y + half.y},
                            withAlpha(color::kBackground, textAlpha_));
        text(ui_.bold, 0.17, middle, color, label);
    }

    void drawContact(const SynapseShape& shape, const Synapse& synapse, bool selected) {
        const ImU32 color = colorOf(synapse);
        const Point start = shape.path[0];
        const Point d = shape.arrival;
        const double length = 1 - 2 * kApothem;
        // Two lanes leave a small gap between them.
        const double half = shape.twoWay ? kLaneOffset - 0.012 : kBridgeHalfWidth;
        box(start, d, 0, length, -half, half, withAlpha(color, 0.33));
        if (synapse.weight > 0) {
            const double shoulder = length * 0.6;
            const ImVec2 arrow[] = {at(start, d, 0, -half), at(start, d, shoulder, -half),
                                    at(start, d, length, 0), at(start, d, shoulder, half),
                                    at(start, d, 0, half)};
            draw_.AddConvexPolyFilled(arrow, 5, color);
        } else {
            box(start, d, 0, length, -half * 0.42, half * 0.42, color);
            box(start, d, length - kBarThickness, length, -half, half, color);
        }

        if (selected) {
            draw_.AddQuad(at(start, d, 0, -half), at(start, d, length, -half),
                          at(start, d, length, half), at(start, d, 0, half), color::kSelected, 2.5f);
        }

        const std::string weight = weightText(synapse);
        const std::string delay = delayText(synapse);
        const double size = shape.twoWay ? 0.075 : 0.105;
        const ImVec2 middle = at(start, d, length * 0.45, 0);
        if (!weight.empty() && !delay.empty()) {
            const float line = view_.pixels(size) * 0.55f;
            text(ui_.bold, size, {middle.x, middle.y - line}, color::kDarkText, weight);
            text(ui_.bold, size, {middle.x, middle.y + line}, color::kDarkText, delay);
        } else if (!weight.empty() || !delay.empty()) {
            text(ui_.bold, size, middle, color::kDarkText, weight + delay);
        }
    }

    template <typename Points>
    void polygon(const Points& points, ImU32 color) {
        ImVec2 screen[8];
        const std::size_t count = std::min(points.size(), std::size(screen));
        for (std::size_t i = 0; i < count; ++i) screen[i] = view_.toScreen(points[i]);
        draw_.AddConvexPolyFilled(screen, static_cast<int>(count), color);
    }

    // Longest beginning of the label that fits, with an ellipsis if cut.
    std::string fittingLabel(const std::string& label) const {
        const float pixels = std::round(view_.pixels(kLabelSize));
        const float room = view_.pixels(1.75 * kApothem);
        const auto width = [&](const std::string& s) {
            return ui_.regular->CalcTextSizeA(pixels, FLT_MAX, 0, s.c_str()).x;
        };
        if (width(label) <= room) return label;
        std::string cut = label;
        while (!cut.empty() && width(cut + "…") > room) {
            // Remove one whole UTF-8 character.
            while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xc0) == 0x80) cut.pop_back();
            if (!cut.empty()) cut.pop_back();
        }
        return cut + "…";
    }

    void drawNeuron(std::size_t i, bool fired) {
        const Neuron& neuron = state_.circuit.neurons[i];
        const Simulator& simulator = state_.session.simulator();
        const Point center = shape_.centers[i];
        const bool refractory = !fired && simulator.refractory()[i] > 0;
        const double strength = refractory ? 0.4 : 1;

        polygon(hexagon(center, kApothem), fired ? color::kSpike : color::kNeuron);
        const std::int32_t potential = simulator.potential()[i];
        if (potential > 0) {
            polygon(filledPart(center, kApothem, static_cast<double>(potential) / neuron.threshold),
                    color::kLevel);
        }
        for (const Point corner : hexagon(center, kApothem)) draw_.PathLineTo(view_.toScreen(corner));
        const float line = std::clamp(view_.pixels(0.024), 1.0f, 4.0f);
        if (state_.selection.neurons.contains(neuron.id)) {
            draw_.PathStroke(color::kSelected, line + 2, ImDrawFlags_Closed);
        } else {
            draw_.PathStroke(withAlpha(color::kOutline, strength), line, ImDrawFlags_Closed);
        }

        if (textAlpha_ == 0) return;
        const ImU32 ink = withAlpha(fired ? color::kDarkText : color::kText, strength);
        const ImVec2 middle = view_.toScreen(center);
        const bool labelled = !neuron.label.empty();
        if (labelled) {
            text(ui_.regular, kLabelSize, {middle.x, middle.y - view_.pixels(0.09)}, ink,
                 fittingLabel(neuron.label));
        }
        const std::string threshold = std::to_string(neuron.threshold);
        // Up to 4 digits fit at full size.
        const double size = 0.19 * std::min(1.0, 4.0 / static_cast<double>(threshold.size()));
        text(ui_.bold, size, {middle.x, middle.y + (labelled ? view_.pixels(0.12) : 0)}, ink,
             threshold);
    }

    void drawSpikes() {
        if (simple_) return;
        const Session& session = state_.session;
        const float radius = view_.pixels(0.055);
        for (std::int64_t age = 0; age < session.memory(); ++age) {
            for (const std::int32_t source : session.firedBefore(age)) {
                const auto i = static_cast<std::size_t>(source);
                for (std::size_t k = shape_.firstSynapse[i]; k < shape_.firstSynapse[i + 1]; ++k) {
                    const SynapseShape& s = shape_.synapses[k];
                    const std::int32_t delay = state_.circuit.synapses[s.synapse].delay;
                    if (age >= delay || !isVisible(s.path)) continue;
                    const double travelled = (static_cast<double>(age) + state_.pendingSteps) / delay;
                    if (travelled == 0) continue;  // still in the source, which is lit
                    const ImVec2 p = view_.toScreen(pointAlong(s, travelled));
                    draw_.AddCircleFilled(p, radius + 1.5f, color::kBackground);
                    draw_.AddCircleFilled(p, radius, color::kSpike);
                }
            }
        }
    }

    // The whole label, when it is cut or too small to read.
    void drawTooltip() {
        if (!ImGui::IsItemHovered() || ui_.gesture.kind != Gesture::Kind::None) return;
        const Point mouse = toPlane(view_.camera, view_.fromCenter(ImGui::GetIO().MousePos));
        for (std::size_t i = 0; i < shape_.centers.size(); ++i) {
            const Point c = shape_.centers[i];
            const std::string& label = state_.circuit.neurons[i].label;
            if (std::hypot(mouse.x - c.x, mouse.y - c.y) > kApothem || label.empty()) continue;
            if (textAlpha_ == 1 && fittingLabel(label) == label) continue;
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{8, 6});
            ImGui::BeginTooltip();
            ImGui::TextUnformatted(label.c_str());
            ImGui::EndTooltip();
            ImGui::PopStyleVar();
        }
    }

    static constexpr double kLabelSize = 0.155;

    const AppState& state_;
    const UiState& ui_;
    const CircuitShape& shape_;
    const View& view_;
    ImDrawList& draw_;
    double scale_;
    double textAlpha_;
    bool simple_ = false;
};

}  // namespace

void drawCircuit(const AppState& state, const UiState& ui, const CircuitShape& shape, const View& view,
                 ImDrawList& drawList) {
    CircuitView(state, ui, shape, view, drawList).draw();
}

}  // namespace hexaxon
