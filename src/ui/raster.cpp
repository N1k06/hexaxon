#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "ui/panels.h"

namespace hexaxon {

namespace {

// Sizes from docs/canvas.png.
constexpr float kNames = 92;
constexpr float kColumn = 24.5f;
constexpr float kRow = 27;
constexpr float kHeader = 34;
constexpr float kCell = 17;
constexpr float kPlot = 84;

class Raster {
public:
    Raster(const AppState& state, UiState& ui, ActionQueue& actions)
        : state_(state), session_(state.session), ui_(ui), actions_(actions),
          draw_(*ImGui::GetWindowDrawList()), min_(ImGui::GetWindowPos()),
          size_(ImGui::GetWindowSize()) {}

    void draw() {
        const auto neurons = observed(state_);
        const bool plot = state_.selection.neurons.size() == 1;
        bottom_ = min_.y + size_.y - 6;
        const float rowsBottom = plot ? bottom_ - kPlot : bottom_;
        columns_ = std::max(1, static_cast<int>((size_.x - kNames - 8) / kColumn));
        const int rows = std::max(1, static_cast<int>((rowsBottom - min_.y - kHeader) / kRow));
        const int hidden = std::max(0, static_cast<int>(neurons.size()) - rows);

        ImGui::SetCursorPos({0, 0});
        ImGui::InvisibleButton("raster", size_);
        showSelected(neurons, rows);
        moveView(hidden);
        handleClick();

        drawHeader(hidden);
        if (neurons.empty()) {
            text(ui_.regular, 14, {min_.x + kNames, min_.y + kHeader + 6}, color::kDimText,
                 "Dai un'etichetta a un neurone, o selezionalo, per vederlo qui");
            return;
        }
        const int first = ui_.rasterRow;
        const int last = std::min(first + rows, static_cast<int>(neurons.size()));
        drawRows(std::vector<std::int32_t>(neurons.begin() + first, neurons.begin() + last));
        if (plot) drawPotential(rowsBottom);
    }

private:
    float columnLeft(std::int64_t step) const {
        return min_.x + kNames + static_cast<float>(step - ui_.rasterStep) * kColumn;
    }
    std::int64_t viewEnd() const { return std::min(ui_.rasterStep + columns_, session_.known()); }
    double strength(std::int64_t step) const { return step > session_.lastStep() ? 0.3 : 1; }

    // Bring the row of a newly selected neuron into view, once.
    void showSelected(const std::vector<std::int32_t>& neurons, int rows) {
        const auto& selected = state_.selection.neurons;
        const std::int32_t id = selected.size() == 1 ? *selected.begin() : 0;
        if (id == ui_.rasterSelected) return;
        ui_.rasterSelected = id;
        if (id == 0) return;
        const auto it = std::ranges::find_if(neurons, [&](std::int32_t i) {
            return state_.circuit.neurons[static_cast<std::size_t>(i)].id == id;
        });
        const int row = static_cast<int>(it - neurons.begin());
        ui_.rasterRow = std::clamp(ui_.rasterRow, row - rows + 1, row);
    }

    void moveView(int hiddenRows) {
        // Follow the simulation when it moves, otherwise stay where the user is.
        const std::int64_t now = session_.lastStep();
        if (now != ui_.rasterFollowed) {
            if (now >= ui_.rasterStep + columns_) ui_.rasterStep = now - columns_ + 1;
            if (now < ui_.rasterStep) ui_.rasterStep = now;
            ui_.rasterFollowed = now;
        }
        const ImGuiIO& io = ImGui::GetIO();
        const float wheel = io.MouseWheel + io.MouseWheelH;  // Shift turns one into the other
        if (ImGui::IsItemHovered() && wheel != 0) {
            const int amount = static_cast<int>(wheel > 0 ? std::ceil(wheel) : std::floor(wheel));
            if (io.KeyShift) {
                ui_.rasterRow -= amount;
            } else {
                ui_.rasterStep -= 3 * amount;
            }
        }
        const std::int64_t oldest = session_.firstKnown();
        ui_.rasterStep = std::clamp(ui_.rasterStep, oldest, std::max(oldest, session_.known() - columns_));
        ui_.rasterRow = std::clamp(ui_.rasterRow, 0, hiddenRows);
    }

    void handleClick() {
        if (!ImGui::IsItemHovered()) return;
        const float x = ImGui::GetIO().MousePos.x - min_.x - kNames;
        if (x < 0) return;
        const std::int64_t step = ui_.rasterStep + static_cast<std::int64_t>(x / kColumn);
        if (step >= viewEnd()) return;
        column(step, withAlpha(color::kButton, 0.5));
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) actions_.push_back(GoToStep{step});
    }

    void column(std::int64_t step, ImU32 color) {
        const float left = columnLeft(step);
        draw_.AddRectFilled({left, min_.y + kHeader - 4}, {left + kColumn, bottom_}, color);
    }

    void text(ImFont* font, float size, ImVec2 position, ImU32 color, const std::string& value) {
        draw_.AddText(font, size, position, color, value.c_str());
    }

    void drawHeader(int hiddenRows) {
        text(ui_.regular, 14, {min_.x + 16, min_.y + 10}, color::kDimText, "Raster");
        const std::int64_t now = session_.lastStep();
        if (now >= ui_.rasterStep && now < ui_.rasterStep + columns_) column(now, color::kButton);
        // Long numbers need more room.
        const std::int64_t every = ui_.rasterStep + columns_ > 9'999 ? 10 : 5;
        for (std::int64_t t = ui_.rasterStep; t < ui_.rasterStep + columns_; ++t) {
            if (t % every != 0) continue;
            const std::string label = std::to_string(t);
            const float width = ui_.regular->CalcTextSizeA(12, FLT_MAX, 0, label.c_str()).x;
            text(ui_.regular, 12, {columnLeft(t) + (kColumn - width) / 2, min_.y + 12},
                 color::kDimText, label);
        }
        if (hiddenRows > 0) {
            const std::string more = "Maiusc+rotella: altre " + std::to_string(hiddenRows) + " righe";
            const float width = ui_.regular->CalcTextSizeA(12, FLT_MAX, 0, more.c_str()).x;
            const ImVec2 corner{min_.x + size_.x - width - 12, min_.y + 12};
            draw_.AddRectFilled({corner.x - 8, corner.y - 4}, {corner.x + width + 12, corner.y + 18}, color::kPanel);
            text(ui_.regular, 12, corner, color::kText, more);
        }
    }

    void drawName(const std::string& name, float middle, bool strong) {
        ImFont* font = strong ? ui_.bold : ui_.regular;
        const float width = font->CalcTextSizeA(13, FLT_MAX, 0, name.c_str()).x;
        const float right = min_.x + kNames - 12;
        draw_.PushClipRect({min_.x + 8, middle - 14}, {right, middle + 14}, true);
        text(font, 13, {std::max(min_.x + 8, right - width), middle - 8}, color::kText, name);
        draw_.PopClipRect();
    }

    void drawRows(const std::vector<std::int32_t>& neurons) {
        std::vector<int> rowOf(state_.circuit.neurons.size(), -1);
        for (std::size_t row = 0; row < neurons.size(); ++row) {
            const auto i = static_cast<std::size_t>(neurons[row]);
            rowOf[i] = static_cast<int>(row);
            const Neuron& neuron = state_.circuit.neurons[i];
            const float top = min_.y + kHeader + static_cast<float>(row) * kRow;
            const bool only = state_.selection.neurons.size() == 1 && state_.selection.neurons.contains(neuron.id);
            drawName(displayName(neuron), top + kRow / 2, only);
            draw_.AddLine({min_.x + kNames, top + kRow}, {min_.x + kNames + static_cast<float>(columns_) * kColumn, top + kRow},
                          color::kButton);
        }
        for (std::int64_t t = ui_.rasterStep; t < viewEnd(); ++t) {
            const ImU32 color = withAlpha(color::kSpike, strength(t));
            for (const std::int32_t i : session_.spikesAt(t)) {
                const int row = rowOf[static_cast<std::size_t>(i)];
                if (row < 0) continue;
                const ImVec2 corner{columnLeft(t) + (kColumn - kCell) / 2,
                                    min_.y + kHeader + static_cast<float>(row) * kRow + (kRow - kCell) / 2};
                draw_.AddRectFilled(corner, {corner.x + kCell, corner.y + kCell}, color);
            }
        }
    }

    void drawPotential(float top) {
        const auto& neurons = state_.circuit.neurons;
        const auto selected = std::ranges::find(neurons, *state_.selection.neurons.begin(), &Neuron::id);
        const float floor = bottom_ - 4;
        const float height = floor - top - 14;
        // The threshold is at 3/4: there is room for what goes beyond it.
        const float unit = 0.75f * height / static_cast<float>(selected->threshold);
        const float threshold = floor - 0.75f * height;

        drawName("potenziale", (top + floor) / 2 + 12, false);
        const auto index = static_cast<std::int32_t>(selected - neurons.begin());
        for (const TracePoint& p : session_.trace(index, ui_.rasterStep, viewEnd() - 1)) {
            if (p.reached == 0) continue;
            const float bar = std::min(static_cast<float>(p.reached) * unit, height);
            const float left = columnLeft(p.step) + (kColumn - kCell) / 2;
            draw_.AddRectFilled({left, floor - bar}, {left + kCell, floor},
                                withAlpha(p.spike ? color::kSpike : color::kLevel, strength(p.step)));
        }
        const float right = min_.x + kNames + static_cast<float>(columns_) * kColumn;
        draw_.AddLine({min_.x + kNames, floor}, {right, floor}, color::kButton);
        for (float x = min_.x + kNames; x < right; x += 10) {
            draw_.AddLine({x, threshold}, {std::min(x + 6, right), threshold}, color::kText);
        }
        drawName("soglia " + std::to_string(selected->threshold), threshold, false);
    }

    const AppState& state_;
    const Session& session_;
    UiState& ui_;
    ActionQueue& actions_;
    ImDrawList& draw_;
    ImVec2 min_;
    ImVec2 size_;
    float bottom_ = 0;
    int columns_ = 1;
};

}  // namespace

void drawRaster(const AppState& state, UiState& ui, ActionQueue& actions) {
    Raster(state, ui, actions).draw();
}

}  // namespace hexaxon
