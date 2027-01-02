#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_stdlib.h>

#include "ui/panels.h"

namespace hexaxon {

namespace {

constexpr float kMargin = 18;

// Text shared by all the elements, or nothing if they differ.
template <typename T, typename Get>
std::optional<std::string> common(const std::vector<const T*>& items, Get get) {
    std::string first = get(*items.front());
    for (const T* item : items) {
        if (get(*item) != first) return std::nullopt;
    }
    return first;
}

class Inspector {
public:
    Inspector(const AppState& state, UiState& ui, ActionQueue& actions)
        : state_(state), ui_(ui), actions_(actions) {}

    void draw() {
        ImGui::SetCursorPosY(18);
        std::vector<const Neuron*> neurons;
        std::vector<std::size_t> indices;
        if (!state_.selection.neurons.empty()) {
            for (std::size_t i = 0; i < state_.circuit.neurons.size(); ++i) {
                const Neuron& n = state_.circuit.neurons[i];
                if (!state_.selection.neurons.contains(n.id)) continue;
                neurons.push_back(&n);
                indices.push_back(i);
            }
        }
        std::vector<const Synapse*> synapses;
        if (!state_.selection.synapses.empty()) {
            for (const Synapse& s : state_.circuit.synapses) {
                if (state_.selection.synapses.contains(keyOf(s))) synapses.push_back(&s);
            }
        }
        if (neurons.empty() && synapses.empty()) {
            line("Nessuna selezione", color::kDimText);
            return;
        }
        if (!neurons.empty()) drawNeurons(neurons);
        if (neurons.size() == 1) drawState(*neurons.front(), indices.front());
        if (!synapses.empty()) drawSynapses(synapses);
    }

private:
    void drawNeurons(const std::vector<const Neuron*>& neurons) {
        title(neurons.size() == 1 ? "Neurone" : std::to_string(neurons.size()) + " neuroni");
        if (const auto t = field("Etichetta", common(neurons, [](const Neuron& n) { return n.label; }))) {
            actions_.push_back(SetLabel{*t});
        }
        integer<SetThreshold>("Soglia", common(neurons, [](const Neuron& n) { return std::to_string(n.threshold); }));
        integer<SetRefractory>("Refrattarietà", common(neurons, [](const Neuron& n) { return std::to_string(n.refractory); }));
        integer<SetLeak>("Perdita", common(neurons, [](const Neuron& n) { return std::to_string(n.leak); }));
        const auto times = common(neurons, [](const Neuron& n) { return formatTimes(n.stimulus); });
        if (const auto t = field("Stimoli", times, "—")) {
            if (auto parsed = parseTimes(*t)) {
                actions_.push_back(SetStimulus{std::move(*parsed)});
            } else {
                actions_.push_back(RejectInput{"Stimoli: servono istanti interi separati da virgole, come 0, 1, 5"});
            }
        }
        ImGui::Dummy({0, 14});
    }

    void drawState(const Neuron& neuron, std::size_t index) {
        const Session& session = state_.session;
        const Simulator& simulator = session.simulator();
        const std::int64_t t = session.lastStep();
        title(t < 0 ? "Stato iniziale" : "Stato a t = " + std::to_string(t));
        value("Potenziale", std::to_string(simulator.potential()[index]) + " / " + std::to_string(neuron.threshold));
        value("Refratt. residua", std::to_string(simulator.refractory()[index]));
        const bool fired = std::ranges::binary_search(simulator.spikes(), static_cast<std::int32_t>(index));
        value("Spike", fired ? "sì" : "no");
        const bool waiting = session.impulseWaiting(static_cast<std::int32_t>(index));
        value("Impulso", waiting ? "in attesa, a t = " + std::to_string(session.nextStep()) : "no");
        ImGui::Dummy({0, 14});
        if (const auto cause = session.explain(static_cast<std::int32_t>(index))) {
            drawCause(neuron, *cause);
        }
    }

    // The terms of the sum that crossed the threshold, as in docs/MODEL.md.
    void drawCause(const Neuron& neuron, const Cause& cause) {
        title("Perché ha sparato");
        if (cause.kept > 0) value("rimasto da prima", signedText(cause.kept));
        if (cause.stimulus) value("stimolo", signedText(neuron.threshold));
        if (cause.impulse) value("impulso manuale", signedText(neuron.threshold));
        for (const Cause::Input& input : cause.inputs) {
            const Neuron& source = state_.circuit.neurons[static_cast<std::size_t>(input.source)];
            const std::string name = displayName(source) + " (t = " + std::to_string(input.sent) + ")";
            value(name.c_str(), signedText(input.weight),
                  input.weight > 0 ? color::kExcites : color::kInhibits);
        }
        value("Totale", std::to_string(cause.total) + " ≥ " + std::to_string(neuron.threshold));
        ImGui::Dummy({0, 14});
    }

    void drawSynapses(const std::vector<const Synapse*>& synapses) {
        title(synapses.size() == 1 ? "Sinapsi" : std::to_string(synapses.size()) + " sinapsi");
        const bool sameEnds = std::ranges::all_of(synapses, [&](const Synapse* s) {
            return s->from == synapses.front()->from && s->to == synapses.front()->to;
        });
        if (sameEnds) {
            value("Da", nameOf(synapses.front()->from));
            value("A", nameOf(synapses.front()->to));
        }
        integer<SetWeight>("Peso", common(synapses, [](const Synapse& s) { return std::to_string(s.weight); }));
        integer<SetDelay>("Ritardo", common(synapses, [](const Synapse& s) { return std::to_string(s.delay); }));
        if (synapses.size() > 1 && sameEnds) drawList(synapses);
    }

    // Synapses that may be drawn as one: a click selects one of them.
    void drawList(std::vector<const Synapse*> synapses) {
        std::ranges::sort(synapses, {}, &Synapse::delay);
        ImGui::Dummy({0, 14});
        title("Una per una");
        for (const Synapse* s : synapses) {
            const ImVec2 corner = ImGui::GetCursorScreenPos();
            const std::string id = "##delay" + std::to_string(s->delay);
            ImGui::SetCursorPosX(kMargin - 6);
            if (ImGui::Selectable(id.c_str(), false, 0, {ImGui::GetWindowWidth() - 2 * kMargin + 12, 24})) {
                actions_.push_back(SelectSynapse{keyOf(*s), false});
            }
            const float y = corner.y + (24 - ImGui::GetTextLineHeight()) / 2;
            ImDrawList& draw = *ImGui::GetWindowDrawList();
            const float left = ImGui::GetWindowPos().x;
            draw.AddText({left + kMargin, y}, color::kDimText, ("ritardo " + std::to_string(s->delay)).c_str());
            draw.AddText({left + column(), y}, s->weight > 0 ? color::kExcites : color::kInhibits,
                         ("peso " + signedText(s->weight)).c_str());
        }
    }

    std::string nameOf(std::int32_t id) const {
        const auto it = std::ranges::find(state_.circuit.neurons, id, &Neuron::id);
        return displayName(*it);
    }

    void line(const std::string& text, ImU32 color) {
        ImGui::SetCursorPosX(kMargin);
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopStyleColor();
    }

    void title(const std::string& text) {
        ImGui::PushFont(ui_.bold, 16);
        line(text, color::kText);
        ImGui::PopFont();
        ImGui::Dummy({0, 12});
    }

    // Column where values begin.
    static float column() { return std::max(128.0f, ImGui::GetWindowWidth() * 0.47f); }

    void value(const char* name, const std::string& text, ImU32 color = color::kText) {
        const ImVec2 corner = ImGui::GetCursorScreenPos();
        ImGui::PushClipRect(corner, {ImGui::GetWindowPos().x + column() - 6, corner.y + 30}, true);
        line(name, color::kDimText);
        ImGui::PopClipRect();
        ImGui::SameLine(column());
        ImGui::PushStyleColor(ImGuiCol_Text, color);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopStyleColor();
        ImGui::Dummy({0, 12});
    }

    // Returns the text when the user confirms it, with Enter or by leaving the
    // field: so typing a value is one change, and one undo.
    std::optional<std::string> field(const char* name, const std::optional<std::string>& current,
                                     const char* emptyHint = "") {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2{10, 6});
        ImGui::SetCursorPosX(kMargin);
        ImGui::AlignTextToFramePadding();
        ImGui::PushStyleColor(ImGuiCol_Text, color::kDimText);
        ImGui::TextUnformatted(name);
        ImGui::PopStyleColor();
        ImGui::SameLine(column());
        ImGui::SetNextItemWidth(ImGui::GetWindowWidth() - column() - kMargin);

        const bool editing = ui_.editedField == name;
        std::string text = editing ? ui_.editedText : current.value_or("");
        ImGui::InputTextWithHint((std::string("##") + name).c_str(), current ? emptyHint : "vari", &text);
        std::optional<std::string> confirmed;
        if (ImGui::IsItemActive()) {
            ui_.editedField = name;
            ui_.editedText = text;
        } else if (editing) {
            if (ImGui::IsItemDeactivatedAfterEdit() && text != current) confirmed = text;
            ui_.editedField.clear();
        }
        ImGui::PopStyleVar();
        ImGui::Dummy({0, 10});
        return confirmed;
    }

    template <typename Set>
    void integer(const char* name, const std::optional<std::string>& current) {
        const auto text = field(name, current);
        if (!text) return;
        if (const auto number = parseInteger(*text)) {
            actions_.push_back(Set{*number});
        } else {
            actions_.push_back(RejectInput{std::string(name) + ": serve un numero intero"});
        }
    }

    const AppState& state_;
    UiState& ui_;
    ActionQueue& actions_;
};

}  // namespace

void drawInspector(const AppState& state, UiState& ui, ActionQueue& actions) {
    Inspector(state, ui, actions).draw();
}

}  // namespace hexaxon
