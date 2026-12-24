#include "ui/canvas.h"

#include <array>
#include <cmath>
#include <numbers>

#include <imgui.h>

#include "core/hex.h"

namespace hexaxon {

namespace {

constexpr float kGridStep = 120.0f;  // logical pixels
constexpr float kApothem = 0.35f;    // in grid steps
constexpr float kOutlineWidth = 2.0f;
constexpr ImU32 kBackground = IM_COL32(0x14, 0x17, 0x1f, 0xff);
constexpr ImU32 kNeuronFill = IM_COL32(0x26, 0x2b, 0x38, 0xff);
constexpr ImU32 kNeuronOutline = IM_COL32(0x8a, 0x92, 0xa3, 0xff);

// Vertices of a hexagon with one vertex on top, clockwise on screen.
std::array<ImVec2, 6> hexagonVertices(ImVec2 center, float apothem) {
    const float radius = apothem * 2.0f / std::numbers::sqrt3_v<float>;
    std::array<ImVec2, 6> vertices;
    for (int i = 0; i < 6; ++i) {
        const float angle = std::numbers::pi_v<float> * (static_cast<float>(i) / 3.0f - 0.5f);
        vertices[i] = {center.x + radius * std::cos(angle), center.y + radius * std::sin(angle)};
    }
    return vertices;
}

}  // namespace

void drawCanvas() {
    const ImGuiViewport& viewport = *ImGui::GetMainViewport();
    ImDrawList& drawList = *ImGui::GetBackgroundDrawList();

    const ImVec2 corner{viewport.Pos.x + viewport.Size.x, viewport.Pos.y + viewport.Size.y};
    drawList.AddRectFilled(viewport.Pos, corner, kBackground);

    const Point position = toPlane(Hex{0, 0});
    const ImVec2 origin = viewport.GetCenter();
    const ImVec2 center{origin.x + static_cast<float>(position.x) * kGridStep,
                        origin.y + static_cast<float>(position.y) * kGridStep};
    const auto vertices = hexagonVertices(center, kApothem * kGridStep);
    const int count = static_cast<int>(vertices.size());
    drawList.AddConvexPolyFilled(vertices.data(), count, kNeuronFill);
    for (int i = 0; i < count; ++i) {
        drawList.PathLineTo(vertices[i]);
    }
    drawList.PathStroke(kNeuronOutline, kOutlineWidth, ImDrawFlags_Closed);
}

}  // namespace hexaxon
