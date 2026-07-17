#pragma once

#include "engine/core/layer.hpp"

class GameSession;

class DoomLayer : public Layer {
public:
    DoomLayer(GameSession& gameSession) : m_gameSession(gameSession) {}

    void update() override;
    void draw() override;
    void gui() override;

public:
    GameSession& m_gameSession;
};