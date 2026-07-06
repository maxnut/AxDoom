#pragma once

#include "args.hpp"
#include "doom/game.hpp"
#include "game_session.hpp"
#include "menu_layer.hpp"
#include "music/music_manager.hpp"
#include "engine/render/buffer.hpp"
#include "engine/core/layer.hpp"
#include "settings.hpp"

namespace wad {
class Map;
}

class ImFont;

class DoomLayer : public Layer {
public:
    DoomLayer(GameSession& gameSession) : m_gameSession(gameSession) {}

    void update() override;
    void draw() override;
    void gui() override;

private:
    void settingsGui();

public:
    GameSession& m_gameSession;

    bool m_settings = false;
};