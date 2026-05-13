#pragma once

#include <imgui.h>
#include <vector>

class Shape;

// Forward declarations from your engine
namespace doom {
    class Game;
    class Map;
    class Mobj;
    struct Linedef;
    struct Vertex;
}

class MapCanvas {
public:
    void addShapeToDraw(const Shape* shape) { m_shapeDrawList.push_back(shape); }
    void draw(doom::Game* game, ImVec2 playerPos, const char* title = "Doom Map");
    
private:
    void handleInput(const ImVec2& canvasPos,
                     const ImVec2& canvasSize,
                     bool hovered);


    void computeBounds(doom::Game* game);

    void drawGrid(ImDrawList* drawList,
                  const ImVec2& canvasPos,
                  const ImVec2& canvasSize);

    void drawLinedefs(ImDrawList* drawList,
                      doom::Game* game,
                      const ImVec2& canvasPos,
                      const ImVec2& canvasSize);

    void drawShape(ImDrawList* drawList, const Shape* shape, doom::Game* game, const ImVec2& canvasPos, const ImVec2& canvasSize);

    void drawMobjs(ImDrawList* drawList,
                   doom::Game* game,
                   const ImVec2& playerPos,
                   const ImVec2& canvasPos,
                   const ImVec2& canvasSize);

    ImVec2 worldToScreen(float x,
                         float y,
                         const ImVec2& canvasPos,
                         const ImVec2& canvasSize) const;

    ImVec2 screenToWorld(const ImVec2& screen,
                         const ImVec2& canvasPos,
                         const ImVec2& canvasSize,
                         float zoom) const;

private:
    float m_zoom = 0.05f;
    ImVec2 m_pan = ImVec2(0.0f, 0.0f);

    float m_minX = 0.0f;
    float m_maxX = 0.0f;
    float m_minY = 0.0f;
    float m_maxY = 0.0f;

    std::vector<const Shape*> m_shapeDrawList;

};