#include <algorithm>
#include <cmath>
#include <optional>
#include <unordered_map>

#include "ui/panels.h"

namespace hexaxon {

namespace {

constexpr float kDragThreshold = 4;   // pixels

bool contains(const View& view, ImVec2 p) {
    return p.x >= view.min.x && p.x < view.max.x && p.y >= view.min.y && p.y < view.max.y;
}

Point mousePoint(const View& view) {
    return toPlane(view.camera, view.fromCenter(ImGui::GetIO().MousePos));
}

const Neuron* neuronAt(const Circuit& circuit, Hex position) {
    const auto it = std::ranges::find(circuit.neurons, position, &Neuron::position);
    return it == circuit.neurons.end() ? nullptr : &*it;
}

// In drawing mode a free point always takes the click, even under a curve.
bool createsAt(const AppState& state, const UiState& ui, Point mouse) {
    return ui.drawing && !state.placing && !hitNeuron(ui.shape, mouse, kBorderOutside).onNeuron() &&
           !neuronAt(state.circuit, nearestHex(mouse));
}

// How far the grabbed neurons have moved.
Hex dragOffset(const Gesture& gesture, Point mouse) {
    return nearestHex({mouse.x - gesture.start.x, mouse.y - gesture.start.y});
}

void click(const AppState& state, const CircuitShape& shape, const Hit& hit, ActionQueue& actions) {
    const bool extend = ImGui::GetIO().KeyShift;
    if (hit.onNeuron()) {
        actions.push_back(SelectNeuron{state.circuit.neurons[hit.index].id, extend});
    } else if (hit.kind == Hit::Kind::Synapse) {
        const Synapse& s = state.circuit.synapses[hit.index];
        const auto drawn = std::ranges::find(shape.synapses, hit.index, &SynapseShape::synapse);
        if (drawn != shape.synapses.end() && !drawn->merged.empty()) {
            actions.push_back(SelectParallel{s.from, s.to, extend});
        } else {
            actions.push_back(SelectSynapse{keyOf(s), extend});
        }
    } else if (!extend) {
        actions.push_back(ClearSelection{});
    }
}

void startDrag(const AppState& state, Gesture& gesture, ActionQueue& actions) {
    switch (gesture.hit.kind) {
        case Hit::Kind::Body: {
            const std::int32_t id = state.circuit.neurons[gesture.hit.index].id;
            if (!state.selection.neurons.contains(id)) actions.push_back(SelectNeuron{id, false});
            gesture.kind = Gesture::Kind::Move;
            break;
        }
        case Hit::Kind::Border: gesture.kind = Gesture::Kind::Connect; break;
        case Hit::Kind::Nothing: gesture.kind = Gesture::Kind::Area; break;
        case Hit::Kind::Synapse: gesture.kind = Gesture::Kind::Ignored; break;
    }
}

// `under` is the neuron under the mouse, if any.
void release(const AppState& state, const CircuitShape& shape, const Gesture& gesture, const Hit& under,
             Point mouse, ActionQueue& actions) {
    const ImGuiIO& io = ImGui::GetIO();
    switch (gesture.kind) {
        case Gesture::Kind::Press: click(state, shape, gesture.hit, actions); break;
        case Gesture::Kind::Move:
            if (const Hex offset = dragOffset(gesture, mouse); offset != Hex{}) {
                actions.push_back(MoveSelection{offset, !io.KeyCtrl});
            }
            break;
        case Gesture::Kind::Connect:
            if (under.onNeuron() && (under.index != gesture.hit.index || gesture.leftHome)) {
                actions.push_back(AddSynapse{state.circuit.neurons[gesture.hit.index].id,
                                             state.circuit.neurons[under.index].id,
                                             io.KeyAlt ? -1 : 1});
            }
            break;
        case Gesture::Kind::Area:
            actions.push_back(SelectArea{{std::min(gesture.start.x, mouse.x), std::min(gesture.start.y, mouse.y)},
                                         {std::max(gesture.start.x, mouse.x), std::max(gesture.start.y, mouse.y)},
                                         io.KeyShift});
            break;
        case Gesture::Kind::Create: actions.push_back(AddNeuron{nearestHex(mouse), !io.KeyCtrl}); break;
        case Gesture::Kind::None:
        case Gesture::Kind::Place:
        case Gesture::Kind::Ignored: break;
    }
}

void dashedLine(ImDrawList& drawList, ImVec2 a, ImVec2 b, ImU32 color, float thickness) {
    constexpr int kDashes = 5;
    for (int i = 0; i < kDashes; ++i) {
        const auto at = [&](float t) { return ImVec2{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; };
        drawList.AddLine(at((i + 0.15f) / kDashes), at((i + 0.75f) / kDashes), color, thickness);
    }
}

void drawFutureContact(const View& view, ImDrawList& drawList, Hex from, Hex to) {
    const Point a = toPlane(from);
    const Point b = toPlane(to);
    const Point d{b.x - a.x, b.y - a.y};
    const auto at = [&](double along, double right) {
        return view.toScreen({a.x + d.x * along - d.y * right, a.y + d.y * along + d.x * right});
    };
    const double w = kBridgeHalfWidth;
    const double end = 1 - kApothem;
    drawList.AddQuadFilled(at(kApothem, -w), at(end, -w), at(end, w), at(kApothem, w),
                           withAlpha(color::kExcites, 0.3));
    dashedLine(drawList, at(kApothem, -w), at(end, -w), color::kExcites, 1.5f);
    dashedLine(drawList, at(kApothem, w), at(end, w), color::kExcites, 1.5f);
    // A small arrow tells the direction.
    drawList.AddTriangleFilled(at(0.4, -0.06), at(0.6, 0), at(0.4, 0.06), color::kExcites);
}

void drawOutline(const View& view, ImDrawList& drawList, Hex position, ImU32 color, float thickness) {
    for (const Point p : hexagon(toPlane(position), kApothem)) drawList.PathLineTo(view.toScreen(p));
    drawList.PathStroke(color, thickness, ImDrawFlags_Closed);
}

// A neuron that does not exist yet.
void drawGhost(const View& view, ImDrawList& drawList, Hex position, ImU32 fill, ImU32 color) {
    for (const Point p : hexagon(toPlane(position), kApothem)) drawList.PathLineTo(view.toScreen(p));
    drawList.PathFillConvex(withAlpha(fill, 0.7));
    drawOutline(view, drawList, position, color, 2.5f);
}

// The neurons being dragged. The one just grabbed becomes the selection only
// when the actions of this frame are applied.
Selection selectionToMove(const AppState& state, const Gesture& gesture) {
    if (!gesture.hit.onNeuron()) return state.selection;
    const std::int32_t grabbed = state.circuit.neurons[gesture.hit.index].id;
    if (state.selection.neurons.contains(grabbed)) return state.selection;
    return {{grabbed}, {}};
}

// Uses the same functions as update, so it shows exactly what will happen.
const UiState::Preview& previewOf(const AppState& state, UiState& ui, Gesture::Kind kind, Hex target,
                                  bool connect) {
    const bool placing = kind == Gesture::Kind::Place;
    const Selection moving = selectionToMove(state, ui.gesture);
    const bool fresh = ui.preview && ui.preview->revision == state.revision &&
                       ui.preview->kind == kind && ui.preview->moving == moving &&
                       ui.preview->target == target && ui.preview->connect == connect &&
                       (!placing || ui.preview->piece == state.placing);
    if (!fresh) {
        UiState::Preview p{state.revision, kind, moving, {}, target, connect, {}, {}, false};
        if (placing) p.piece = state.placing;
        p.circuit = placing ? withPiece(state.circuit, *state.placing, state.nextId, target, connect)
                    : kind == Gesture::Kind::Create
                        ? withNeuron(state.circuit, state.nextId, target, connect)
                        : withMove(state.circuit, moving, target, connect);
        p.valid = !findError(p.circuit);
        if (kind == Gesture::Kind::Move) {
            Circuit moved = p.circuit;
            moved.synapses.resize(state.circuit.synapses.size());  // the new ones come after
            p.shape = shapeOf(moved);
        }
        ui.preview = std::move(p);
    }
    return *ui.preview;
}

void drawPreview(const AppState& state, const UiState::Preview& preview, const View& view,
                 ImDrawList& drawList) {
    const auto& neurons = preview.circuit.neurons;
    std::unordered_map<std::int32_t, Hex> positionOf;
    for (const Neuron& n : neurons) positionOf[n.id] = n.position;
    const std::size_t inside = state.placing ? state.placing->synapses.size() : 0;
    if (preview.valid) {
        // New synapses come after the existing ones.
        for (std::size_t k = state.circuit.synapses.size(); k < preview.circuit.synapses.size(); ++k) {
            const Synapse& s = preview.circuit.synapses[k];
            const Hex from = positionOf.at(s.from);
            const Hex to = positionOf.at(s.to);
            if (k >= state.circuit.synapses.size() + inside) {
                drawFutureContact(view, drawList, from, to);
            } else {
                // The piece keeps its own synapses: lines are enough to recognize it.
                drawList.AddLine(view.toScreen(toPlane(from)), view.toScreen(toPlane(to)),
                                 withAlpha(s.weight > 0 ? color::kExcites : color::kInhibits, 0.6), 1.5f);
            }
        }
    }
    const ImU32 color = preview.valid ? color::kSelected : color::kInvalid;
    const ImU32 fill = preview.kind == Gesture::Kind::Create ? color::kFutureNeuron : color::kNeuron;
    for (std::size_t i = 0; i < neurons.size(); ++i) {
        if (i >= state.circuit.neurons.size()) {
            drawGhost(view, drawList, neurons[i].position, fill, color);
        } else if (!preview.valid && neurons[i].position != state.circuit.neurons[i].position) {
            drawOutline(view, drawList, neurons[i].position, color, 3.5f);  // see shapeToDraw
        }
    }
}

void drawFutureSynapse(const AppState& state, const UiState& ui, const View& view, ImDrawList& drawList) {
    const ImU32 color = ImGui::GetIO().KeyAlt ? color::kInhibits : color::kExcites;
    const Point mouse = mousePoint(view);
    const Hit under = hitNeuron(ui.shape, mouse, kBorderOutside);
    const Point source = ui.shape.centers[ui.gesture.hit.index];
    const double length = std::hypot(mouse.x - source.x, mouse.y - source.y);
    if (length > kApothem) {
        const Point d{(mouse.x - source.x) / length, (mouse.y - source.y) / length};
        drawList.AddLine(view.toScreen({source.x + d.x * kApothem, source.y + d.y * kApothem}),
                         view.toScreen(mouse), color, 2.5f);
        drawList.AddCircleFilled(view.toScreen(mouse), 5, color);
    }
    if (under.onNeuron() && (under.index != ui.gesture.hit.index || ui.gesture.leftHome)) {
        drawOutline(view, drawList, state.circuit.neurons[under.index].position, color, 3.5f);
    }
}

bool hoversCanvas(const View& view) {
    return ImGui::IsWindowHovered() && contains(view, ImGui::GetIO().MousePos) &&
           !ImGui::IsKeyDown(ImGuiKey_Space) && !ImGui::IsMouseDown(ImGuiMouseButton_Middle);
}

// Tells, before pressing, that dragging from here connects instead of moving.
void drawConnectable(const AppState& state, const UiState& ui, const View& view, ImDrawList& drawList) {
    Hit hit = ui.gesture.hit;
    if (ui.gesture.kind == Gesture::Kind::None) {
        if (!hoversCanvas(view)) return;
        hit = hitTest(ui.shape, mousePoint(view), kPickDistance / view.camera.scale);
    }
    if (hit.kind != Hit::Kind::Border) return;
    drawOutline(view, drawList, state.circuit.neurons[hit.index].position,
                ImGui::GetIO().KeyAlt ? color::kInhibits : color::kExcites, 3.5f);
}

}  // namespace

void handleGestures(const AppState& state, UiState& ui, const View& view, ActionQueue& actions) {
    Gesture& gesture = ui.gesture;
    const Point mouse = mousePoint(view);
    const auto under = [&] { return hitTest(ui.shape, mouse, kPickDistance / view.camera.scale); };

    if (gesture.kind == Gesture::Kind::None && state.placing) {
        if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            !ImGui::IsKeyDown(ImGuiKey_Space)) {
            actions.push_back(Place{nearestHex(mouse), !ImGui::GetIO().KeyCtrl});
            gesture.kind = Gesture::Kind::Ignored;  // until the button is released
        }
        return;
    }
    if (gesture.kind == Gesture::Kind::None) {
        if (!ImGui::IsItemHovered() || !ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
            ImGui::IsKeyDown(ImGuiKey_Space)) {
            return;
        }
        gesture = {Gesture::Kind::Press, under(), mouse, false};
        if (ui.drawing) {
            // Clicks in quick succession are separate clicks here: the second
            // one must not send a pulse to the neuron just created.
            if (createsAt(state, ui, mouse)) gesture.hit = {};
            return;
        }
        if (!ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) return;
        if (gesture.hit.onNeuron()) {
            actions.push_back(SelectNeuron{state.circuit.neurons[gesture.hit.index].id, false});
            actions.push_back(PulseSelection{});
            gesture.kind = Gesture::Kind::Ignored;  // until the button is released
        } else if (!neuronAt(state.circuit, nearestHex(mouse))) {
            gesture.kind = Gesture::Kind::Create;
        }
        return;
    }

    // The circuit cannot change under a gesture, except by keyboard.
    if (gesture.hit.onNeuron() && gesture.hit.index >= state.circuit.neurons.size()) {
        gesture = {};
        return;
    }
    if (gesture.hit.kind == Hit::Kind::Synapse && gesture.hit.index >= state.circuit.synapses.size()) {
        gesture = {};
        return;
    }

    if (gesture.kind == Gesture::Kind::Press &&
        ImGui::IsMouseDragging(ImGuiMouseButton_Left, kDragThreshold)) {
        startDrag(state, gesture, actions);
    }
    if (gesture.kind == Gesture::Kind::Connect && !gesture.leftHome) {
        const Hit hit = hitNeuron(ui.shape, mouse, kBorderOutside);
        gesture.leftHome = !hit.onNeuron() || hit.index != gesture.hit.index;
    }
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        // Releasing outside the canvas cancels, except for a rectangle.
        if (contains(view, ImGui::GetIO().MousePos) || gesture.kind == Gesture::Kind::Area) {
            if (gesture.kind == Gesture::Kind::Press && gesture.hit.kind == Hit::Kind::Nothing &&
                createsAt(state, ui, mouse)) {
                gesture.kind = Gesture::Kind::Create;
            }
            release(state, ui.shape, gesture, hitNeuron(ui.shape, mouse, kBorderOutside), mouse, actions);
            // This frame is drawn before the action is applied: it must not
            // show the old places again.
            const Hex offset = dragOffset(gesture, mouse);
            if (gesture.kind == Gesture::Kind::Move && offset != Hex{}) {
                const auto& preview = previewOf(state, ui, gesture.kind, offset, !ImGui::GetIO().KeyCtrl);
                if (preview.valid) {
                    ui.shape = preview.shape;
                    ui.shapeRevision.reset();
                }
            }
        }
        gesture = {};
        ui.preview.reset();
    }
}

const CircuitShape& shapeToDraw(const AppState& state, UiState& ui, const View& view) {
    if (ui.gesture.kind != Gesture::Kind::Move) return ui.shape;
    const Hex offset = dragOffset(ui.gesture, mousePoint(view));
    if (offset == Hex{}) return ui.shape;
    return previewOf(state, ui, Gesture::Kind::Move, offset, !ImGui::GetIO().KeyCtrl).shape;
}

void drawGesture(const AppState& state, UiState& ui, const View& view, ImDrawList& drawList) {
    const Point mouse = mousePoint(view);
    const bool connect = !ImGui::GetIO().KeyCtrl;
    if (state.placing && ui.gesture.kind == Gesture::Kind::None && contains(view, ImGui::GetIO().MousePos)) {
        drawPreview(state, previewOf(state, ui, Gesture::Kind::Place, nearestHex(mouse), connect), view, drawList);
        return;
    }
    switch (ui.gesture.kind) {
        case Gesture::Kind::None:
        case Gesture::Kind::Press:
            if (hoversCanvas(view) && createsAt(state, ui, mouse)) {
                drawPreview(state, previewOf(state, ui, Gesture::Kind::Create, nearestHex(mouse), connect), view, drawList);
            } else {
                drawConnectable(state, ui, view, drawList);
            }
            break;
        case Gesture::Kind::Move:
            if (const Hex offset = dragOffset(ui.gesture, mouse); offset != Hex{}) {
                drawPreview(state, previewOf(state, ui, Gesture::Kind::Move, offset, connect), view, drawList);
            }
            break;
        case Gesture::Kind::Create:
            drawPreview(state, previewOf(state, ui, Gesture::Kind::Create, nearestHex(mouse), connect), view, drawList);
            break;
        case Gesture::Kind::Connect:
            drawConnectable(state, ui, view, drawList);
            drawFutureSynapse(state, ui, view, drawList);
            break;
        case Gesture::Kind::Area: {
            const ImVec2 a = view.toScreen(ui.gesture.start);
            const ImVec2 b = ImGui::GetIO().MousePos;
            const ImVec2 min{std::min(a.x, b.x), std::min(a.y, b.y)};
            const ImVec2 max{std::max(a.x, b.x), std::max(a.y, b.y)};
            drawList.AddRectFilled(min, max, withAlpha(color::kExcites, 0.12));
            drawList.AddRect(min, max, withAlpha(color::kExcites, 0.8));
            break;
        }
        default: break;
    }
}

}  // namespace hexaxon
