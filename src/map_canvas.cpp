#include "map_canvas.hpp"
#include "doom/game.hpp"
#include "mesher.hpp"

#include <memory>
#include <algorithm>
#include <cmath>

using namespace doom;

void MapCanvas::draw(Game* game, ImVec2 playerPos, const ShapeNew* shape, const char* title) {
    if (!game)
        return;

    {
    ImGui::Begin(title);

    ImVec2 canvasSize = ImGui::GetContentRegionAvail();

    if (canvasSize.x < 50.0f) canvasSize.x = 50.0f;
    if (canvasSize.y < 50.0f) canvasSize.y = 50.0f;

    ImVec2 canvasPos = ImGui::GetCursorScreenPos();

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    // Canvas background
    drawList->AddRectFilled(
        canvasPos,
        ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
        IM_COL32(30, 30, 30, 255)
    );

    drawList->AddRect(
        canvasPos,
        ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
        IM_COL32(255, 255, 255, 255)
    );

    // Invisible button so we can interact with the canvas
    ImGui::InvisibleButton("map_canvas", canvasSize);

    bool hovered = ImGui::IsItemHovered();

    handleInput(canvasPos, canvasSize, hovered);

    computeBounds(game);

    drawGrid(drawList, canvasPos, canvasSize);

    drawLinedefs(drawList, game, canvasPos, canvasSize);

    drawMobjs(drawList, game, playerPos, canvasPos, canvasSize);

    ImGui::End();
    }

    {
    ImGui::Begin("Shape");
    ImVec2 canvasSize = ImGui::GetContentRegionAvail();

    if (canvasSize.x < 50.0f) canvasSize.x = 50.0f;
    if (canvasSize.y < 50.0f) canvasSize.y = 50.0f;

    ImVec2 canvasPos = ImGui::GetCursorScreenPos();

    ImDrawList* drawList = ImGui::GetWindowDrawList();

    // Canvas background
    drawList->AddRectFilled(
        canvasPos,
        ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
        IM_COL32(30, 30, 30, 255)
    );

    drawList->AddRect(
        canvasPos,
        ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + canvasSize.y),
        IM_COL32(255, 255, 255, 255)
    );

    // Invisible button so we can interact with the canvas
    ImGui::InvisibleButton("map_canvas", canvasSize);

    bool hovered = ImGui::IsItemHovered();

    handleInput(canvasPos, canvasSize, hovered);
    if(shape) drawShape(drawList, shape, game, canvasPos, canvasSize);
    ImGui::End();
    }
}

void MapCanvas::handleInput(const ImVec2& canvasPos,
                    const ImVec2& canvasSize,
                    bool hovered) {
    ImGuiIO& io = ImGui::GetIO();

    if (hovered) {
        // Zoom
        if (io.MouseWheel != 0.0f) {
            float oldZoom = m_zoom;

            m_zoom *= (io.MouseWheel > 0.0f) ? 1.1f : 0.9f;

            m_zoom = std::clamp(m_zoom, 0.001f, 10.0f);

            // Zoom towards mouse
            ImVec2 mouse = io.MousePos;

            ImVec2 before = screenToWorld(mouse, canvasPos, canvasSize, oldZoom);
            ImVec2 after  = screenToWorld(mouse, canvasPos, canvasSize, m_zoom);

            m_pan.x += (after.x - before.x) * m_zoom;
            m_pan.y += (after.y - before.y) * m_zoom;
        }

        // Pan
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Right)) {
            ImVec2 delta = io.MouseDelta;

            m_pan.x += delta.x;
            m_pan.y += delta.y;
        }
    }
}

void MapCanvas::computeBounds(Game* game) {
    bool first = true;

    for (const Linedef& line : game->m_map.m_linedefs) {
        if (!line.v1 || !line.v2)
            continue;

        float x1 = line.v1->m_x.toFloat();
        float y1 = line.v1->m_y.toFloat();
        float x2 = line.v2->m_x.toFloat();
        float y2 = line.v2->m_y.toFloat();

        if (first) {
            m_minX = m_maxX = x1;
            m_minY = m_maxY = y1;
            first = false;
        }

        m_minX = std::min({m_minX, x1, x2});
        m_maxX = std::max({m_maxX, x1, x2});

        m_minY = std::min({m_minY, y1, y2});
        m_maxY = std::max({m_maxY, y1, y2});
    }
}

void MapCanvas::drawGrid(ImDrawList* drawList,
                const ImVec2& canvasPos,
                const ImVec2& canvasSize) {
    constexpr float GRID_STEP = 128.0f;

    float scaledStep = GRID_STEP * m_zoom;

    if (scaledStep < 8.0f)
        return;

    ImU32 color = IM_COL32(60, 60, 60, 255);

    float startX = std::fmod(m_pan.x, scaledStep);
    float startY = std::fmod(m_pan.y, scaledStep);

    for (float x = startX; x < canvasSize.x; x += scaledStep) {
        drawList->AddLine(
            ImVec2(canvasPos.x + x, canvasPos.y),
            ImVec2(canvasPos.x + x, canvasPos.y + canvasSize.y),
            color
        );
    }

    for (float y = startY; y < canvasSize.y; y += scaledStep) {
        drawList->AddLine(
            ImVec2(canvasPos.x, canvasPos.y + y),
            ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + y),
            color
        );
    }
}

void MapCanvas::drawLinedefs(ImDrawList* drawList,
                    Game* game,
                    const ImVec2& canvasPos,
                    const ImVec2& canvasSize) {
    for (const Linedef& line : game->m_map.m_linedefs) {
        if (!line.v1 || !line.v2)
            continue;

        ImVec2 p1 = worldToScreen(
            line.v1->m_x.toFloat(),
            line.v1->m_y.toFloat(),
            canvasPos,
            canvasSize
        );

        ImVec2 p2 = worldToScreen(
            line.v2->m_x.toFloat(),
            line.v2->m_y.toFloat(),
            canvasPos,
            canvasSize
        );

        drawList->AddLine(
            p1,
            p2,
            IM_COL32(220, 220, 220, 255),
            1.0f
        );
    }
}

void MapCanvas::drawMobjs(ImDrawList* drawList,
                Game* game,
                const ImVec2& playerPos,
                const ImVec2& canvasPos,
                const ImVec2& canvasSize) {
    for (const auto& mobjPtr : game->m_mobjList) {
        if (!mobjPtr)
            continue;

        const Mobj& mo = *mobjPtr;

        ImVec2 pos = worldToScreen(
            mo.x.toFloat(),
            mo.y.toFloat(),
            canvasPos,
            canvasSize
        );

        drawList->AddCircleFilled(
            pos,
            4.0f,
            IM_COL32(255, 80, 80, 255)
        );
    }

    ImVec2 pos = worldToScreen(
        playerPos.x,
        playerPos.y,
        canvasPos,
        canvasSize
    );

    drawList->AddCircleFilled(
        pos,
        4.0f,
        IM_COL32(255, 0, 80, 255)
    );
}

ImVec2 MapCanvas::worldToScreen(float x,
                        float y,
                        const ImVec2& canvasPos,
                        const ImVec2& canvasSize) const {
    // Doom coordinates:
    // +X right
    // +Y up
    //
    // Screen coordinates:
    // +X right
    // +Y down
    //
    // So Y must be flipped.

    float centerX = canvasPos.x + canvasSize.x * 0.5f;
    float centerY = canvasPos.y + canvasSize.y * 0.5f;

    return ImVec2(
        centerX + x * m_zoom + m_pan.x,
        centerY - y * m_zoom + m_pan.y
    );
}

ImVec2 MapCanvas::screenToWorld(const ImVec2& screen,
                        const ImVec2& canvasPos,
                        const ImVec2& canvasSize,
                        float zoom) const {
    float centerX = canvasPos.x + canvasSize.x * 0.5f;
    float centerY = canvasPos.y + canvasSize.y * 0.5f;

    return ImVec2(
        (screen.x - centerX - m_pan.x) / zoom,
        -(screen.y - centerY - m_pan.y) / zoom
    );
}

void MapCanvas::drawShape(ImDrawList* drawList, const ShapeNew* shape, doom::Game* game, const ImVec2& canvasPos, const ImVec2& canvasSize) {
    auto& map = game->m_map;
    for(int i = -1; i < (int)shape->m_vertices.size() - 1; i++) {
        doom::Vertex start = i == -1 ? map.m_vertices[shape->m_vertices.back()] : map.m_vertices[shape->m_vertices[i]];
        doom::Vertex end = map.m_vertices[shape->m_vertices[i+1]];

        ImVec2 p1 = worldToScreen(
            start.m_x.toFloat(),
            start.m_y.toFloat(),
            canvasPos,
            canvasSize
        );

        ImVec2 p2 = worldToScreen(
            end.m_x.toFloat(),
            end.m_y.toFloat(),
            canvasPos,
            canvasSize
        );

        drawList->AddLine(
            p1,
            p2,
            IM_COL32(220, 220, 220, 255),
            1.0f
        );
    }
}