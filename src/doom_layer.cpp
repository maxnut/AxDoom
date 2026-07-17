#include "doom_layer.hpp"
#include "game_session.hpp"

using namespace doom;

void DoomLayer::update() {
    m_gameSession.update();
}

void DoomLayer::draw() {
    m_gameSession.draw();
}

void DoomLayer::gui() {
    ImGuiViewport* viewport = ImGui::GetMainViewport();

    char buffer[64];
    snprintf(buffer,
             sizeof(buffer),
             "%.3f ms/frame (%.1f FPS)",
             1000.0f / ImGui::GetIO().Framerate,
             ImGui::GetIO().Framerate);
    ImVec2 ts = ImGui::CalcTextSize(buffer);
    ImGui::GetForegroundDrawList()->AddText(
        ImVec2(viewport->Pos.x + viewport->Size.x - ts.x - 10, viewport->Pos.y + 10), IM_COL32(0, 255, 0, 255), buffer);
}