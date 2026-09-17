#pragma once

#include "engine/render/stretch.hpp"

namespace doom {
class Game;
}

class GUIRenderer;

class ExtendedHud {
public:
    ExtendedHud(GUIRenderer& guiRenderer, doom::Game* game)
        : m_guiRenderer(guiRenderer)
        , m_game(game) {}

    void draw();

private:
    GUIRenderer& m_guiRenderer;
    doom::Game* m_game;

    double m_timer = 0;
    double m_sum = 0;
    uint64_t m_frames = 0;
    uint64_t m_fps = 0;
};