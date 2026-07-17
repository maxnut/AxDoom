#pragma once

#include "engine/core/layer.hpp"

class GameSession;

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